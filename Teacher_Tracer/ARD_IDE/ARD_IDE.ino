/*
  Teacher Tracker - ONE RC522 reader + 16x2 I2C LCD + 2 LEDs + buzzer
  Scans are saved to Google Sheets through the Python bridge on your PC.

  How it works:
    1. A card is tapped on the reader
    2. The Arduino sends   SCAN,1,<card UID>   to the PC over USB
    3. teacher_location_bridge.py sends it to your Google Sheet (Apps Script)
    4. The PC replies   G,<Teacher name>   or   R,<reason>
    5. The LCD shows the name, the green LED lights and the buzzer beeps
       (or "Sorry!" + red LED for unknown cards / problems)

  Libraries (Library Manager):
      "MFRC522"            by GithubCommunity
      "LiquidCrystal I2C"  by Frank de Brabander

  Wiring:
    RC522:  SDA->D10  SCK->D13  MOSI->D11  MISO->D12  RST->D9
            3.3V->3V3 (NOT 5V!)  GND->GND
    LCD:    GND->GND  VCC->5V  SDA->A4  SCL->A5
    LED 1 (OK)    -> D4 through a 220 ohm resistor, short leg to GND
    LED 2 (error) -> D5 through a 220 ohm resistor, short leg to GND
    Buzzer (+) -> D6, other pin to GND
*/

#include <SPI.h>
#include <MFRC522.h>
#include <Wire.h>
#include <LiquidCrystal_I2C.h>

#define SS_PIN    10
#define RST_PIN   9
#define LED1_PIN  4      // OK
#define LED2_PIN  5      // error
#define BUZZER    6

MFRC522 rfid(SS_PIN, RST_PIN);
LiquidCrystal_I2C lcd(0x27, 16, 2);    // try 0x3F if the screen stays blank

const unsigned long SCAN_DELAY    = 2000;    // ignore repeat reads for 2 s
const unsigned long MESSAGE_TIME  = 3000;    // how long a message stays on the LCD
const unsigned long REPLY_TIMEOUT = 20000;   // how long to wait for the PC

unsigned long lastScan = 0;
unsigned long messageUntil = 0;
unsigned long replyDeadline = 0;
bool showingMessage = false;
bool waitingReply = false;

char buf[40];
byte bufLen = 0;

void setup() {
  Serial.begin(9600);
  SPI.begin();

  pinMode(LED1_PIN, OUTPUT);
  pinMode(LED2_PIN, OUTPUT);
  pinMode(BUZZER, OUTPUT);

  lcd.init();
  lcd.backlight();
  showMessage("Starting...", "");

  // LEDs + buzzer self-test
  digitalWrite(LED1_PIN, HIGH);
  digitalWrite(LED2_PIN, HIGH);
  tone(BUZZER, 1000, 300);
  delay(600);
  digitalWrite(LED1_PIN, LOW);
  digitalWrite(LED2_PIN, LOW);

  // Reader check
  rfid.PCD_Init();
  byte v = rfid.PCD_ReadRegister(MFRC522::VersionReg);
  if (v == 0x00 || v == 0xFF) {
    showMessage("Reader FAIL", "Check wiring");
    delay(2500);
  }

  showIdle();
  Serial.println(F("READY"));
}

void loop() {
  handleReply();

  // PC did not answer in time
  if (waitingReply && millis() > replyDeadline) {
    waitingReply = false;
    showMessage("No reply from PC", "Run Python app");
    signal(false);
  }

  // Back to the welcome screen
  if (showingMessage && !waitingReply && millis() > messageUntil) {
    showingMessage = false;
    showIdle();
  }

  if (!waitingReply && rfid.PICC_IsNewCardPresent() && rfid.PICC_ReadCardSerial()) {
    if (millis() - lastScan > SCAN_DELAY) {
      lastScan = millis();
      Serial.print(F("SCAN,1,"));
      printUID();
      Serial.println();
      showMessage("Checking...", "");
      waitingReply = true;
      replyDeadline = millis() + REPLY_TIMEOUT;
    }
    rfid.PICC_HaltA();
    rfid.PCD_StopCrypto1();
  }
}

// ---------- LCD ----------

void showIdle() {
  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print(F("Welcome! Please"));
  lcd.setCursor(0, 1);
  lcd.print(F("scan ID here"));
}

void printTrim(const char* s) {
  for (byte i = 0; i < 16 && s[i]; i++) lcd.print(s[i]);
}

void showMessage(const char* line1, const char* line2) {
  lcd.clear();
  lcd.setCursor(0, 0);
  printTrim(line1);
  lcd.setCursor(0, 1);
  printTrim(line2);
  messageUntil = millis() + MESSAGE_TIME;
  showingMessage = true;
}

// ---------- Reply from the PC ----------

void handleReply() {
  while (Serial.available()) {
    char c = Serial.read();
    if (c == '\n') {
      buf[bufLen] = 0;
      processReply();
      bufLen = 0;
    } else if (c != '\r' && bufLen < sizeof(buf) - 1) {
      buf[bufLen++] = c;
    }
  }
}

void processReply() {
  if (bufLen < 1) return;
  const char* text = (bufLen > 2) ? buf + 2 : "";

  if (buf[0] == 'G') {
    waitingReply = false;
    showMessage("Welcome!", text);
    signal(true);
  } else if (buf[0] == 'R') {
    waitingReply = false;
    showMessage("Sorry!", text);
    signal(false);
  }
}

// ---------- LEDs and buzzer ----------

void signal(bool ok) {
  if (ok) {
    digitalWrite(LED1_PIN, HIGH);
    tone(BUZZER, 1500, 150);
    delay(300);
    digitalWrite(LED1_PIN, LOW);
  } else {
    digitalWrite(LED2_PIN, HIGH);
    tone(BUZZER, 400, 600);
    delay(700);
    digitalWrite(LED2_PIN, LOW);
  }
}

void printUID() {
  for (byte i = 0; i < rfid.uid.size; i++) {
    if (rfid.uid.uidByte[i] < 0x10) Serial.print('0');
    Serial.print(rfid.uid.uidByte[i], HEX);
  }
}