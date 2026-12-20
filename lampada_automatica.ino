#include <WiFi.h>
#include <WebServer.h>
#include <Wire.h>
#include <LiquidCrystal_I2C.h>

// --- REDE WI-FI (MODO ACCESS POINT) ---
const char* WIFI_SSID = "CasaAutomatica";
const char* WIFI_PASS = ""; // Vazio = aberta; se preencher, use >= 8 caracteres

// --- RELÉ (GPIO 26 / JQC-3FF-S-Z) ---
const int PINO_RELE = 33;
const int RELE_LIGADO = HIGH;     // Maioria dos módulos azuis aciona em LOW
const int RELE_DESLIGADO = LOW; // Se o seu inverter, troque LOW <-> HIGH

// --- LCD I2C (SDA=21, SCL=22) ---
const uint8_t LCD_ADDR = 0x27; // Se não aparecer nada, teste 0x3F
LiquidCrystal_I2C lcd(LCD_ADDR, 16, 2);

WebServer server(80);
bool lampadaLigada = false;
String ipString = "0.0.0.0";

void atualizarLCD() {
  lcd.clear();

  lcd.setCursor(0, 0);
  lcd.print(lampadaLigada ? "LUZ: ACESA" : "LUZ: APAGADA");

  lcd.setCursor(0, 1);
  String linhaIP = "IP:" + ipString;
  if (linhaIP.length() > 16) {
    linhaIP = linhaIP.substring(0, 16);
  }
  lcd.print(linhaIP);
}

void setLampada(bool estado) {
  lampadaLigada = estado;
  digitalWrite(PINO_RELE, lampadaLigada ? RELE_LIGADO : RELE_DESLIGADO);
  atualizarLCD();
}

const char DASHBOARD_HTML[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html lang="pt-BR">
<head>
  <meta charset="UTF-8">
  <meta name="viewport" content="width=device-width, initial-scale=1.0">
  <title>ESP32 • Dashboard Lâmpada</title>
  <style>
    :root {
      --bg: #0f172a;
      --card: #1e293b;
      --text: #f8fafc;
      --muted: #94a3b8;
      --on: #22c55e;
      --off: #ef4444;
      --accent: #38bdf8;
    }
    * { box-sizing: border-box; font-family: system-ui, -apple-system, sans-serif; }
    body {
      margin: 0;
      min-height: 100vh;
      display: grid;
      place-items: center;
      background: radial-gradient(circle at top, #1e293b, var(--bg));
      color: var(--text);
      padding: 20px;
    }
    .card {
      width: 100%;
      max-width: 420px;
      background: var(--card);
      border: 1px solid rgba(255,255,255,0.08);
      border-radius: 20px;
      padding: 24px;
      box-shadow: 0 20px 45px rgba(0,0,0,0.45);
    }
    .header {
      display: flex;
      justify-content: space-between;
      align-items: center;
      margin-bottom: 18px;
    }
    h1 { font-size: 1.25rem; margin: 0; }
    .pill {
      font-size: 0.78rem;
      padding: 6px 10px;
      border-radius: 999px;
      background: rgba(56,189,248,0.14);
      color: var(--accent);
      font-weight: 600;
    }
    .status-box {
      display: flex;
      align-items: center;
      gap: 14px;
      background: rgba(15,23,42,0.65);
      border-radius: 14px;
      padding: 16px;
      margin-bottom: 18px;
    }
    .bulb {
      width: 18px;
      height: 18px;
      border-radius: 50%;
      background: var(--off);
      box-shadow: 0 0 14px var(--off);
      transition: all 0.25s ease;
    }
    .bulb.on {
      background: var(--on);
      box-shadow: 0 0 18px var(--on);
    }
    .status-label { font-size: 0.82rem; color: var(--muted); }
    .status-value { font-size: 1.15rem; font-weight: 700; }
    .actions {
      display: grid;
      grid-template-columns: 1fr 1fr;
      gap: 12px;
      margin-bottom: 18px;
    }
    button {
      border: 0;
      border-radius: 12px;
      padding: 15px 12px;
      font-size: 1rem;
      font-weight: 700;
      cursor: pointer;
      transition: transform 0.08s ease, opacity 0.2s ease;
    }
    button:active { transform: scale(0.97); }
    .btn-on { background: var(--on); color: #052e16; }
    .btn-off { background: var(--off); color: #fff; }
    .meta {
      font-size: 0.84rem;
      color: var(--muted);
      display: flex;
      justify-content: space-between;
      border-top: 1px solid rgba(255,255,255,0.08);
      padding-top: 14px;
    }
    .meta strong { color: var(--text); }
  </style>
</head>
<body>
  <main class="card">
    <div class="header">
      <h1>Controle de Lâmpada</h1>
      <span class="pill">AP Local</span>
    </div>

    <section class="status-box">
      <div id="bulb" class="bulb"></div>
      <div>
        <div class="status-label">Estado atual</div>
        <div id="statusText" class="status-value">DESLIGADA</div>
      </div>
    </section>

    <section class="actions">
      <button class="btn-on" onclick="comando('/api/ligar')">LIGAR</button>
      <button class="btn-off" onclick="comando('/api/desligar')">DESLIGAR</button>
    </section>

    <footer class="meta">
      <span>Rede: <strong>CasaAutomatica</strong></span>
      <span>IP: <strong id="ipText">192.168.4.1</strong></span>
    </footer>
  </main>

  <script>
    function renderEstado(data) {
      const ligada = Boolean(data.ligada);
      const bulb = document.getElementById('bulb');
      const statusText = document.getElementById('statusText');
      const ipText = document.getElementById('ipText');

      statusText.textContent = ligada ? 'ACESA' : 'APAGADA';
      bulb.classList.toggle('on', ligada);
      if (data.ip) ipText.textContent = data.ip;
    }

    async function atualizarEstado() {
      try {
        const res = await fetch('/api/estado', { cache: 'no-store' });
        if (res.ok) renderEstado(await res.json());
      } catch (_) {}
    }

    async function comando(rota) {
      try {
        const res = await fetch(rota, { method: 'POST' });
        if (res.ok) renderEstado(await res.json());
      } catch (_) {}
    }

    atualizarEstado();
    setInterval(atualizarEstado, 2500);
  </script>
</body>
</html>
)rawliteral";

String estadoJson() {
  String json = "{\"ligada\":";
  json += lampadaLigada ? "true" : "false";
  json += ",\"ip\":\"" + ipString + "\"}";
  return json;
}

void handleRoot() {
  server.send(200, "text/html; charset=utf-8", DASHBOARD_HTML);
}

void handleEstado() {
  server.send(200, "application/json; charset=utf-8", estadoJson());
}

void handleLigar() {
  setLampada(true);
  server.send(200, "application/json; charset=utf-8", estadoJson());
}

void handleDesligar() {
  setLampada(false);
  server.send(200, "application/json; charset=utf-8", estadoJson());
}

void setup() {
  Serial.begin(115200);

  pinMode(PINO_RELE, OUTPUT);
  digitalWrite(PINO_RELE, RELE_DESLIGADO);
  lampadaLigada = false;

  Wire.begin(21, 22);
  lcd.init();
  lcd.backlight();
  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print("Subindo Wi-Fi...");
  lcd.setCursor(0, 1);
  lcd.print("CasaAutomatica");

  WiFi.softAP(WIFI_SSID, WIFI_PASS);
  ipString = WiFi.softAPIP().toString();

  Serial.print("AP: ");
  Serial.println(WIFI_SSID);
  Serial.print("IP: ");
  Serial.println(ipString);

  atualizarLCD();

  server.on("/", HTTP_GET, handleRoot);
  server.on("/api/estado", HTTP_GET, handleEstado);
  server.on("/api/ligar", HTTP_POST, handleLigar);
  server.on("/api/desligar", HTTP_POST, handleDesligar);

  server.begin();
}

void loop() {
  server.handleClient();
}
