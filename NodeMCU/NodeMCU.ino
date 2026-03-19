// ============================================================
//  RFID CHECK-IN — NodeMCU (ESP8266) HTTP Server
//
//  Receives scan log entries from Arduino over Serial,
//  serves them as plain text via a simple HTTP server.
//
//  Wiring:
//    NodeMCU RX (D7 / GPIO13) ← Arduino TX  (via voltage divider)
//    NodeMCU GND              ← Arduino GND  (shared ground)
//    NodeMCU powered via USB  (do NOT share 5V with Arduino)
//
//  Usage:
//    1. Set WIFI_SSID and WIFI_PASS below
//    2. Upload to NodeMCU
//    3. Open Serial Monitor at 115200 to see assigned IP
//    4. Open http://<IP>/ in any browser on the same network
//    5. Refresh the page to see new scans appear
// ============================================================

#include <ESP8266WiFi.h>
#include <ESP8266WebServer.h>
#include <SoftwareSerial.h>

// ── WiFi Credentials ─────────────────────────────────────────
#define WIFI_SSID   "Students"
#define WIFI_PASS   "NeQ6vAvWst"

// ── Serial from Arduino ──────────────────────────────────────
#define ARDUINO_RX_PIN  13   // D7 — receives from Arduino TX
#define ARDUINO_TX_PIN  15   // D8 — not connected
#define ARDUINO_BAUD    9600

// ── Log Settings ─────────────────────────────────────────────
#define LOG_MAX  30

// ── Objects ──────────────────────────────────────────────────
SoftwareSerial arduinoSerial(ARDUINO_RX_PIN, ARDUINO_TX_PIN);
ESP8266WebServer server(80);

// ── Log Storage ──────────────────────────────────────────────
String scanLog[LOG_MAX];
byte   logCount = 0;
byte   logHead  = 0;


// ============================================================
//  HTTP HANDLERS
// ============================================================

void handleRoot() {
  String page = "<!DOCTYPE html><html><head>"
    "<meta charset='utf-8'>"
    "<meta http-equiv='refresh' content='5'>"
    "<title>RFID Scan Log</title>"
    "<style>"
      "body{font-family:monospace;background:#111;color:#eee;padding:2rem;}"
      "h1{font-size:1.1rem;color:#aaa;margin-bottom:1rem;}"
      "p.empty{color:#555;}"
      ".entry{padding:0.35rem 0;border-bottom:1px solid #222;font-size:0.9rem;}"
      ".ts{color:#5af;}"
      ".txt{color:#efe;margin-left:0.5rem;}"
    "</style>"
    "</head><body>"
    "<h1>RFID Scan Log &mdash; " + String(logCount) + " entries (newest first)</h1>";

  if (logCount == 0) {
    page += "<p class='empty'>No scans yet. Waiting for cards...</p>";
  } else {
    byte last = (logHead == 0) ? LOG_MAX - 1 : logHead - 1;
    for (byte i = 0; i < logCount; i++) {
      byte idx = (last + LOG_MAX - i) % LOG_MAX;
      String entry = scanLog[idx];
      String ts = "", txt = entry;
      if (entry.startsWith("[")) {
        int close = entry.indexOf(']');
        if (close > 0) {
          ts  = entry.substring(0, close + 1);
          txt = entry.substring(close + 1);
        }
      }
      page += "<div class='entry'><span class='ts'>" + ts +
              "</span><span class='txt'>" + txt + "</span></div>";
    }
  }
  page += "</body></html>";
  server.send(200, "text/html", page);
}

void handleText() {
  String out = "";
  if (logCount == 0) {
    out = "No scans yet.\n";
  } else {
    byte last = (logHead == 0) ? LOG_MAX - 1 : logHead - 1;
    for (byte i = 0; i < logCount; i++) {
      byte idx = (last + LOG_MAX - i) % LOG_MAX;
      out += scanLog[idx] + "\n";
    }
  }
  server.send(200, "text/plain", out);
}

void handleNotFound() {
  server.send(404, "text/plain", "Not found");
}


// ============================================================
//  SETUP
// ============================================================
void setup() {
  Serial.begin(115200);
  arduinoSerial.begin(ARDUINO_BAUD);

  Serial.println();
  Serial.println("Connecting to WiFi...");
  WiFi.begin(WIFI_SSID, WIFI_PASS);

  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print('.');
  }

  Serial.println();
  Serial.print("Connected. IP address: ");
  Serial.println(WiFi.localIP());

  server.on("/",     handleRoot);
  server.on("/text", handleText);
  server.onNotFound(handleNotFound);
  server.begin();

  Serial.println("HTTP server started. Listening for Arduino...");
}


// ============================================================
//  LOOP
// ============================================================
void loop() {
  server.handleClient();
  receiveFromArduino();
}


// ============================================================
//  SERIAL RECEIVE
// ============================================================
void receiveFromArduino() {
  static String lineBuffer = "";

  while (arduinoSerial.available()) {
    char c = (char)arduinoSerial.read();
    if (c == '\n') {
      lineBuffer.trim();
      if (lineBuffer.length() > 0) {
        storeEntry(lineBuffer);
        Serial.print("Received: ");
        Serial.println(lineBuffer);
      }
      lineBuffer = "";
    } else if (c != '\r') {
      lineBuffer += c;
      if (lineBuffer.length() > 80) lineBuffer = "";
    }
  }
}

void storeEntry(const String& entry) {
  scanLog[logHead] = entry;
  logHead = (logHead + 1) % LOG_MAX;
  if (logCount < LOG_MAX) logCount++;
}