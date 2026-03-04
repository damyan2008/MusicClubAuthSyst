#include <SPI.h>
#include <MFRC522.h>

// Pin definitions for Arduino Uno
#define RST_PIN 9          // Reset pin
#define SS_PIN 10          // Slave Select pin

MFRC522 mfrc522(SS_PIN, RST_PIN);  // Create MFRC522 instance
MFRC522::MIFARE_Key key;

// Data storage for writing/reading - MUST be at least 18 bytes for MIFARE_Read
byte dataBlock[18];
byte blockAddr = 4;     // Data block to read/write
char inputBuffer[20];
int inputIndex = 0;

void setup() {
  Serial.begin(9600);
  while (!Serial);
  
  SPI.begin();           // Init SPI bus
  mfrc522.PCD_Init();    // Init MFRC522 card
  
  // Prepare the key for authentication
  // Using default key FFFFFFFFFFFF
  for (byte i = 0; i < 6; i++) {
    key.keyByte[i] = 0xFF;
  }
  
  Serial.println(F("\n\nRFID RC522 Card Reader/Writer"));
  Serial.println(F("=============================="));
  Serial.println(F("1. Read card UID"));
  Serial.println(F("2. Write text to card"));
  Serial.println(F("3. Read data from card"));
  Serial.println(F("4. Format card"));
  Serial.println(F("==============================\n"));
  
  printMenu();
}

void loop() {
  // Check for serial input
  if (Serial.available()) {
    char command = Serial.read();
    
    switch (command) {
      case '1':
        readCardUID();
        break;
      case '2':
        writeToCard();
        break;
      case '3':
        readFromCard();
        break;
      case '4':
        formatCard();
        break;
      case '\n':
      case '\r':
        break;  // Ignore newline/carriage return
      default:
        Serial.println(F("Invalid command!"));
        printMenu();
    }
  }
  
  // Always check for new cards
  if (!mfrc522.PICC_IsNewCardPresent())
    return;
  
  if (!mfrc522.PICC_ReadCardSerial())
    return;
}

void printMenu() {
  Serial.println(F("Select operation:"));
  Serial.println(F("1. Read card UID"));
  Serial.println(F("2. Write text to card"));
  Serial.println(F("3. Read data from card"));
  Serial.println(F("4. Format card"));
}

void readCardUID() {
  Serial.println(F("\n=== Read Card UID ==="));
  Serial.println(F("Waiting for card..."));
  
  // Wait for card
  uint32_t startTime = millis();
  while (!mfrc522.PICC_IsNewCardPresent()) {
    if (millis() - startTime > 10000) {
      Serial.println(F("Timeout - no card detected"));
      printMenu();
      return;
    }
    delay(100);
  }
  
  if (!mfrc522.PICC_ReadCardSerial()) {
    Serial.println(F("Failed to read card!"));
    printMenu();
    return;
  }
  
  // Print card type
  Serial.print(F("Card Type: "));
  MFRC522::PICC_Type piccType = mfrc522.PICC_GetType(mfrc522.uid.sak);
  Serial.println(mfrc522.PICC_GetTypeName(piccType));
  
  // Print UID
  Serial.print(F("Card UID: "));
  for (byte i = 0; i < mfrc522.uid.size; i++) {
    if (mfrc522.uid.uidByte[i] < 0x10)
      Serial.print(F("0"));
    Serial.print(mfrc522.uid.uidByte[i], HEX);
  }
  Serial.println();
  
  // Print card details
  Serial.print(F("UID size: "));
  Serial.println(mfrc522.uid.size);
  
  mfrc522.PICC_HaltA();
  mfrc522.PCD_StopCrypto1();
  printMenu();
}

void writeToCard() {
  Serial.println(F("\n=== Write Text to Card ==="));
  Serial.println(F("Waiting for card..."));
  
  // Wait for card
  uint32_t startTime = millis();
  while (!mfrc522.PICC_IsNewCardPresent()) {
    if (millis() - startTime > 10000) {
      Serial.println(F("Timeout - no card detected"));
      printMenu();
      return;
    }
    delay(100);
  }
  
  if (!mfrc522.PICC_ReadCardSerial()) {
    Serial.println(F("Failed to read card!"));
    printMenu();
    return;
  }
  
  Serial.println(F("Card detected!"));
  Serial.print(F("Card UID: "));
  printHex(mfrc522.uid.uidByte, mfrc522.uid.size);
  
  // Authenticate using key A
  Serial.println(F("Authenticating..."));
  MFRC522::StatusCode status = (MFRC522::StatusCode)mfrc522.PCD_Authenticate(
    MFRC522::PICC_CMD_MF_AUTH_KEY_A, blockAddr, &key, &(mfrc522.uid));
  
  if (status != MFRC522::STATUS_OK) {
    Serial.print(F("PCD_Authenticate() failed: "));
    Serial.println(mfrc522.GetStatusCodeName(status));
    mfrc522.PICC_HaltA();
    mfrc522.PCD_StopCrypto1();
    printMenu();
    return;
  }
  
  // Get text input from user
  Serial.println(F("Enter text to write (max 16 characters):"));
  memset(dataBlock, 0, sizeof(dataBlock));
  
  inputIndex = 0;
  uint32_t inputTimeout = millis();
  while (millis() - inputTimeout < 5000) {
    if (Serial.available()) {
      char c = Serial.read();
      if (c == '\n' || c == '\r')
        break;
      if (inputIndex < 16) {
        dataBlock[inputIndex++] = c;
        Serial.write(c);
      }
    }
  }
  Serial.println();
  
  Serial.print(F("Writing: "));
  for (int i = 0; i < 16; i++) {
    if (dataBlock[i] >= 32 && dataBlock[i] <= 126)
      Serial.write(dataBlock[i]);
    else
      Serial.print(F("."));
  }
  Serial.println();
  
  // Write data to the block - need exactly 16 bytes
  status = (MFRC522::StatusCode)mfrc522.MIFARE_Write(blockAddr, dataBlock, 16);
  
  if (status != MFRC522::STATUS_OK) {
    Serial.print(F("MIFARE_Write() failed: "));
    Serial.println(mfrc522.GetStatusCodeName(status));
  } else {
    Serial.println(F("Write successful!"));
  }
  
  mfrc522.PICC_HaltA();
  mfrc522.PCD_StopCrypto1();
  printMenu();
}

void readFromCard() {
  Serial.println(F("\n=== Read Data from Card ==="));
  Serial.println(F("Waiting for card..."));
  
  // Wait for card
  uint32_t startTime = millis();
  while (!mfrc522.PICC_IsNewCardPresent()) {
    if (millis() - startTime > 10000) {
      Serial.println(F("Timeout - no card detected"));
      printMenu();
      return;
    }
    delay(100);
  }
  
  if (!mfrc522.PICC_ReadCardSerial()) {
    Serial.println(F("Failed to read card!"));
    printMenu();
    return;
  }
  
  Serial.println(F("Card detected!"));
  Serial.print(F("Card UID: "));
  printHex(mfrc522.uid.uidByte, mfrc522.uid.size);
  
  // Authenticate
  Serial.println(F("Authenticating..."));
  MFRC522::StatusCode status = (MFRC522::StatusCode)mfrc522.PCD_Authenticate(
    MFRC522::PICC_CMD_MF_AUTH_KEY_A, blockAddr, &key, &(mfrc522.uid));
  
  if (status != MFRC522::STATUS_OK) {
    Serial.print(F("PCD_Authenticate() failed: "));
    Serial.println(mfrc522.GetStatusCodeName(status));
    mfrc522.PICC_HaltA();
    mfrc522.PCD_StopCrypto1();
    printMenu();
    return;
  }
  
  // Read block - buffer MUST be at least 18 bytes
  memset(dataBlock, 0, sizeof(dataBlock));
  byte bufferSize = 18;
  status = (MFRC522::StatusCode)mfrc522.MIFARE_Read(blockAddr, dataBlock, &bufferSize);
  
  if (status != MFRC522::STATUS_OK) {
    Serial.print(F("MIFARE_Read() failed: "));
    Serial.println(mfrc522.GetStatusCodeName(status));
  } else {
    Serial.println(F("Data read successfully!"));
    Serial.print(F("Raw data: "));
    printHex(dataBlock, 16);
    
    Serial.print(F("Text: "));
    for (int i = 0; i < 16; i++) {
      if (dataBlock[i] >= 32 && dataBlock[i] <= 126) {  // Printable ASCII
        Serial.write(dataBlock[i]);
      } else {
        Serial.print(F("."));
      }
    }
    Serial.println();
  }
  
  mfrc522.PICC_HaltA();
  mfrc522.PCD_StopCrypto1();
  printMenu();
}

void formatCard() {
  Serial.println(F("\n=== Format Card ==="));
  Serial.println(F("WARNING: This will erase the card!"));
  Serial.println(F("Send 'Y' to confirm: "));
  
  uint32_t confirmTimeout = millis();
  char confirm = 0;
  while (millis() - confirmTimeout < 5000) {
    if (Serial.available()) {
      confirm = Serial.read();
      break;
    }
  }
  
  if (confirm != 'Y' && confirm != 'y') {
    Serial.println(F("Format cancelled."));
    printMenu();
    return;
  }
  
  Serial.println(F("Waiting for card..."));
  
  // Wait for card
  uint32_t startTime = millis();
  while (!mfrc522.PICC_IsNewCardPresent()) {
    if (millis() - startTime > 10000) {
      Serial.println(F("Timeout - no card detected"));
      printMenu();
      return;
    }
    delay(100);
  }
  
  if (!mfrc522.PICC_ReadCardSerial()) {
    Serial.println(F("Failed to read card!"));
    printMenu();
    return;
  }
  
  // Clear multiple data blocks
  memset(dataBlock, 0, sizeof(dataBlock));
  
  for (byte block = 1; block < 64; block++) {
    // Skip trailer blocks
    if (block % 4 == 3)
      continue;
    
    MFRC522::StatusCode status = (MFRC522::StatusCode)mfrc522.PCD_Authenticate(
      MFRC522::PICC_CMD_MF_AUTH_KEY_A, block, &key, &(mfrc522.uid));
    
    if (status == MFRC522::STATUS_OK) {
      mfrc522.MIFARE_Write(block, dataBlock, 16);
      Serial.print(F("."));
    }
  }
  
  Serial.println();
  Serial.println(F("Format complete!"));
  
  mfrc522.PICC_HaltA();
  mfrc522.PCD_StopCrypto1();
  printMenu();
}

void printHex(byte *buffer, byte bufferSize) {
  for (byte i = 0; i < bufferSize; i++) {
    if (buffer[i] < 0x10)
      Serial.print(F("0"));
    Serial.print(buffer[i], HEX);
  }
  Serial.println();
}