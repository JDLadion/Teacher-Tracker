
/*
  RFID TEACHER TRACKER - ONE READER VERSION

  Components:
  - Arduino Uno R3
  - 1 RC522 RFID Reader
  - I2C 16x2 LCD
  - Green LED
  - Red LED
  - Active Buzzer

  FEATURES:
  1. LCD welcome screen
  2. Reads RFID card UID
  3. Checks if card is registered
  4. Green LED = Registered card
  5. Red LED = Unknown card
  6. Buzzer sound feedback
  7. Prints UID on Serial Monitor

  LIBRARIES:
  - MFRC522 by GithubCommunity
  - LiquidCrystal I2C by Frank de Brabander

  WIRING:
  RC522:
  SDA  -> D10
  SCK  -> D13
  MOSI -> D11
  MISO -> D12
  RST  -> D9
  3.3V -> 3V3 (use proper logic-level shifting)
  GND  -> GND

  LCD:
  GND -> GND
  VCC -> 5V (if supported by module)
  SDA -> A4
  SCL -> A5

  LEDs:
  Green LED -> D4 (220 ohm resistor)
  Red LED   -> D5 (220 ohm resistor)

  BUZZER:
  Positive -> D6
  Negative -> GND
*/

#include <SPI.h>
#include <MFRC522.h>
#include <Wire.h>
#include <LiquidCrystal_I2C.h>

// ---------------- PIN CONFIGURATION ----------------

#define SS_PIN 10
#define RST_PIN 9

#define GREEN_LED 4
#define RED_LED 5
#define BUZZER 6

// ---------------- LCD CONFIGURATION ----------------

// Change 0x27 to 0x3F if necessary
LiquidCrystal_I2C lcd(0x27, 16, 2);

// ---------------- RFID CONFIGURATION ----------------

MFRC522 rfid(SS_PIN, RST_PIN);

// Add registered card UIDs here.
// Replace the example UID with your actual card UID.

const char* registeredUIDs[] = {
  "4594F704",
  "Sharmaine",
  11,
  "Female"
};

const byte TOTAL_REGISTERED =
  sizeof(registeredUIDs) / sizeof(registeredUIDs[0]);

// ----------------------------------------------------
// SETUP
// ----------------------------------------------------

void setup() {

  Serial.begin(9600);

  SPI.begin();
  rfid.PCD_Init();

  pinMode(GREEN_LED, OUTPUT);
  pinMode(RED_LED, OUTPUT);
  pinMode(BUZZER, OUTPUT);

  lcd.init();
  lcd.backlight();

  // Turn everything off first
  digitalWrite(GREEN_LED, LOW);
  digitalWrite(RED_LED, LOW);
  noTone(BUZZER);

  // Startup message
  lcd.setCursor(0, 0);
  lcd.print("RFID Teacher");
  lcd.setCursor(0, 1);
  lcd.print("Starting...");

  delay(1500);

  // Test green LED
  digitalWrite(GREEN_LED, HIGH);
  delay(400);
  digitalWrite(GREEN_LED, LOW);

  // Test red LED
  digitalWrite(RED_LED, HIGH);
  delay(400);
  digitalWrite(RED_LED, LOW);

  // Test buzzer
  tone(BUZZER, 1000, 300);
  delay(500);

  // Check RFID reader
  byte version = rfid.PCD_ReadRegister(
    MFRC522::VersionReg);

  Serial.print("RFID Reader Version: 0x");
  Serial.println(version, HEX);

  if (version == 0x00 || version == 0xFF) {

    lcd.clear();
    lcd.setCursor(0, 0);
    lcd.print("RFID ERROR!");
    lcd.setCursor(0, 1);
    lcd.print("Check wiring");

    digitalWrite(RED_LED, HIGH);

    Serial.println("ERROR: RFID reader not detected!");

    while (true) {
      delay(100);
    }
  }

  Serial.println("RFID Reader Ready!");
  Serial.println("Tap your card.");

  showWelcome();
}

// ----------------------------------------------------
// MAIN LOOP
// ----------------------------------------------------

void loop() {

  // Check if a new card is available
  if (!rfid.PICC_IsNewCardPresent()) {
    return;
  }

  // Read the card
  if (!rfid.PICC_ReadCardSerial()) {
    return;
  }

  // Convert UID into readable text
  char cardUID[21];

  getCardUID(cardUID);

  Serial.println("---------------------");
  Serial.print("Card UID: ");
  Serial.println(cardUID);

  // Check if card is registered
  if (isRegistered(cardUID)) {

    Serial.println("STATUS: REGISTERED");

    registeredCard(cardUID);

  } else {

    Serial.println("STATUS: UNKNOWN CARD");

    unknownCard(cardUID);
  }

  // Stop communication with the card
  rfid.PICC_HaltA();
  rfid.PCD_StopCrypto1();

  delay(1500);

  // Return to welcome screen
  showWelcome();
}

// ----------------------------------------------------
// WELCOME SCREEN
// ----------------------------------------------------

void showWelcome() {

  lcd.clear();

  lcd.setCursor(0, 0);
  lcd.print("Teacher Tracker");

  lcd.setCursor(0, 1);
  lcd.print("Please scan here");

  digitalWrite(GREEN_LED, LOW);
  digitalWrite(RED_LED, LOW);
  noTone(BUZZER);
}

// ----------------------------------------------------
// REGISTERED CARD
// ----------------------------------------------------

void registeredCard(const char* uid) {

  lcd.clear();

  lcd.setCursor(0, 0);
  lcd.print("Welcome!");

  lcd.setCursor(0, 1);
  lcd.print(uid);

  digitalWrite(GREEN_LED, HIGH);
  digitalWrite(RED_LED, LOW);

  // Positive beep
  tone(BUZZER, 1500, 300);

  delay(2000);

  digitalWrite(GREEN_LED, LOW);
}

// ----------------------------------------------------
// UNKNOWN CARD
// ----------------------------------------------------

void unknownCard(const char* uid) {

  lcd.clear();

  lcd.setCursor(0, 0);
  lcd.print("Sorry!");

  lcd.setCursor(0, 1);
  lcd.print("Unknown card");

  digitalWrite(GREEN_LED, LOW);
  digitalWrite(RED_LED, HIGH);

  // Alert sound
  tone(BUZZER, 500, 700);

  delay(2000);

  digitalWrite(RED_LED, LOW);
}

// ----------------------------------------------------
// CHECK REGISTERED UID
// ----------------------------------------------------

bool isRegistered(const char* uid) {

  for (byte i = 0; i < TOTAL_REGISTERED; i++) {

    if (strcmp(uid, registeredUIDs[i]) == 0) {
      return true;
    }
  }

  return false;
}

// ----------------------------------------------------
// CONVERT RFID UID TO TEXT
// ----------------------------------------------------

void getCardUID(char* output) {

  const char hex[] = "0123456789ABCDEF";

  byte size = rfid.uid.size;

  // RC522 supports up to 10 UID bytes
  if (size > 10) {
    size = 10;
  }

  for (byte i = 0; i < size; i++) {

    output[i * 2] =
      hex[rfid.uid.uidByte[i] >> 4];

    output[i * 2 + 1] =
      hex[rfid.uid.uidByte[i] & 0x0F];
  }

  output[size * 2] = '\0';
}
