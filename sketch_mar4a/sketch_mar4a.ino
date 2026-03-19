// ============================================================
//  RFID CHECK-IN SYSTEM — Arduino side
//  Sends each scan log entry to NodeMCU over Hardware Serial
//
//  NOTE: Hardware Serial (pins 0/1) is shared with USB.
//  Disconnect NodeMCU TX/RX wires before uploading this sketch.
//  Serial Monitor will not work while NodeMCU is connected.
//
//  RC522 Wiring:
//    VCC  → 3.3V  (never 5V!)
//    GND  → GND
//    SDA  → Pin 10
//    SCK  → Pin 13
//    MOSI → Pin 11
//    MISO → Pin 12
//    RST  → Pin 9
//
//  DS1302 Wiring:
//    VCC  → 5V
//    GND  → GND
//    CLK  → Pin 7
//    DAT  → Pin 6
//    RST  → Pin 8
//
//  NodeMCU Wiring:
//    Arduino TX (Pin 1) → 1kΩ → node → NodeMCU RX (D7)
//                                node → 2kΩ → GND   (voltage divider)
//    Arduino GND        → NodeMCU GND  (shared ground)
//
//  LEDs:
//    Pin 3 — waiting  (always ON when idle)
//    Pin 5 — scanning (flashes on scan)
// ============================================================

#include <SPI.h>
#include <MFRC522.h>
#include <ThreeWire.h>
#include <RtcDS1302.h>

// ── Pin Definitions ──────────────────────────────────────────
#define RST_PIN        9
#define SS_PIN         10

#define RTC_CLK        7
#define RTC_DAT        6
#define RTC_RST        8

#define LED_WAITING    3
#define LED_SCANNING   5

// ── Timing Constants ─────────────────────────────────────────
#define COOLDOWN_MS    2000
#define FLASH_ON_MS    120
#define FLASH_OFF_MS   80
#define FLASH_COUNT    3

// ── RFID Data ────────────────────────────────────────────────
#define DATA_BLOCK     4
#define BUFFER_SIZE    18
#define UID_MAX_BYTES  10

// ── Log Settings ─────────────────────────────────────────────
#define LOG_MAX        20

// ── Serial Protocol ──────────────────────────────────────────
// Each entry is sent as a single line terminated with '\n'.
// Format: [YYYY-MM-DD HH:MM:SS] cardtext\n
#define SERIAL_BAUD    9600

// ── Objects ──────────────────────────────────────────────────
MFRC522 rfid(SS_PIN, RST_PIN);
MFRC522::MIFARE_Key defaultKey;

ThreeWire rtcWire(RTC_DAT, RTC_CLK, RTC_RST);
RtcDS1302<ThreeWire> rtc(rtcWire);

// ── State ────────────────────────────────────────────────────
byte     lastUID[UID_MAX_BYTES];
byte     lastUIDSize = 0;
uint32_t lastScanTime = 0;

// ── Log Storage ──────────────────────────────────────────────
String scanLog[LOG_MAX];
byte   logCount = 0;
byte   logHead  = 0;


// ============================================================
//  SETUP
// ============================================================
void setup() {
  Serial.begin(SERIAL_BAUD);

  rtc.Begin();
  if (rtc.GetIsWriteProtected()) rtc.SetIsWriteProtected(false);
  if (!rtc.GetIsRunning())       rtc.SetIsRunning(true);
  rtc.SetDateTime(RtcDateTime(__DATE__, __TIME__));

  SPI.begin();
  rfid.PCD_Init();
  for (byte i = 0; i < 6; i++) defaultKey.keyByte[i] = 0xFF;

  pinMode(LED_WAITING,  OUTPUT);
  pinMode(LED_SCANNING, OUTPUT);
  digitalWrite(LED_WAITING,  HIGH);
  digitalWrite(LED_SCANNING, LOW);
}


// ============================================================
//  LOOP
// ============================================================
void loop() {
  if (!rfid.PICC_IsNewCardPresent()) return;
  if (!rfid.PICC_ReadCardSerial())   return;

  if (isDuplicate(rfid.uid.uidByte, rfid.uid.size)) {
    rfid.PICC_HaltA();
    rfid.PCD_StopCrypto1();
    return;
  }

  saveUID(rfid.uid.uidByte, rfid.uid.size);
  lastScanTime = millis();

  digitalWrite(LED_WAITING, LOW);
  flashLED(LED_SCANNING, FLASH_COUNT);
  digitalWrite(LED_WAITING, HIGH);

  char cardText[17] = {0};
  bool readOK = readBlock(DATA_BLOCK, cardText);

  RtcDateTime now = rtc.GetDateTime();

  if (readOK) {
    String entry = buildEntry(now, cardText);
    storeEntry(entry);
    Serial.println(entry);
  }

  rfid.PICC_HaltA();
  rfid.PCD_StopCrypto1();
}


// ============================================================
//  ENTRY HELPERS
// ============================================================

String buildTimestamp(const RtcDateTime& dt) {
  char buf[20];
  snprintf(buf, sizeof(buf), "%04u-%02u-%02u %02u:%02u:%02u",
    dt.Year(), dt.Month(),  dt.Day(),
    dt.Hour(), dt.Minute(), dt.Second());
  return String(buf);
}

String buildEntry(const RtcDateTime& dt, const char* text) {
  return "[" + buildTimestamp(dt) + "] " + String(text);
}

void storeEntry(const String& entry) {
  scanLog[logHead] = entry;
  logHead = (logHead + 1) % LOG_MAX;
  if (logCount < LOG_MAX) logCount++;
}


// ============================================================
//  RFID HELPERS
// ============================================================

bool readBlock(byte blockAddr, char* text) {
  byte buffer[BUFFER_SIZE];
  byte bufferSize = BUFFER_SIZE;

  MFRC522::StatusCode status = rfid.PCD_Authenticate(
    MFRC522::PICC_CMD_MF_AUTH_KEY_A,
    blockAddr, &defaultKey, &(rfid.uid));

  if (status != MFRC522::STATUS_OK) return false;

  status = rfid.MIFARE_Read(blockAddr, buffer, &bufferSize);
  if (status != MFRC522::STATUS_OK) return false;

  for (byte i = 0; i < 16; i++) {
    char c = (char)buffer[i];
    text[i] = isPrintable(c) ? c : '.';
  }
  text[16] = '\0';
  return true;
}

void flashLED(byte led, byte count) {
  for (byte i = 0; i < count; i++) {
    digitalWrite(led, HIGH); delay(FLASH_ON_MS);
    digitalWrite(led, LOW);  delay(FLASH_OFF_MS);
  }
}

bool isDuplicate(const byte* uid, byte uidSize) {
  if (uidSize != lastUIDSize) return false;
  if ((millis() - lastScanTime) > COOLDOWN_MS) return false;
  for (byte i = 0; i < uidSize; i++) {
    if (uid[i] != lastUID[i]) return false;
  }
  return true;
}

void saveUID(const byte* uid, byte uidSize) {
  lastUIDSize = uidSize;
  for (byte i = 0; i < uidSize && i < UID_MAX_BYTES; i++) {
    lastUID[i] = uid[i];
  }
}