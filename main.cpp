#include <Arduino.h>
/* Smart Door Lock: Arduino Mega 2560
   Card + PIN, intruder alarm, growing lockout, PIN and cards saved in memory.
   Libraries: Keypad, MFRC522, LiquidCrystal I2C (Servo, SPI, EEPROM are built in)
*/
#include <SPI.h>
#include <EEPROM.h>
#include <Servo.h>
#include <Keypad.h>
#include <MFRC522.h>
#include <LiquidCrystal_I2C.h>

const byte BUTTON = 6, DOOR = 7, BUZZER = 8, SERVO_PIN = 9;
const byte GREEN = 11, RED = 12, RFID_RST = 5, RFID_SS = 53;
const char MASTER[] = "902468";          // admin code: CHANGE IT
const byte MAX_CARDS = 5, MAGIC = 0x5A;
const int A_MAGIC = 0, A_PIN = 1, A_COUNT = 10, A_CARDS = 11;

char keys[4][4] = {{'1','2','3','A'}, {'4','5','6','B'},
                   {'7','8','9','C'}, {'*','0','#','D'}};
byte rowPins[4] = {22, 23, 24, 25}, colPins[4] = {26, 27, 28, 29};
Keypad keypad = Keypad(makeKeymap(keys), rowPins, colPins, 4, 4);
MFRC522 rfid(RFID_SS, RFID_RST);
LiquidCrystal_I2C lcd(0x27, 16, 2);      // try 0x3F if the screen is blank
Servo lockServo;

enum State {S_IDLE, S_ENTER_PIN, S_OPEN, S_BLOCKED, S_ADMIN_CODE, S_ADMIN_MENU, S_NEW_PIN, S_NEW_CARD};
State state = S_IDLE;
unsigned long since = 0, closedAt = 0;
String input, pin;
byte fails = 0, level = 0;
bool alarmOn = false;

void show(const char *a, const char *b = "") {
  lcd.clear();
  lcd.print(a);
  lcd.setCursor(0, 1);
  lcd.print(b);
}

void logEvent(const char *msg) {         // view in Serial Monitor
  Serial.print(millis() / 1000);
  Serial.print(F(" s: "));
  Serial.println(msg);
}

void go(State next) {
  state = next;
  since = millis();
  input = "";
  if (next == S_IDLE)       show("LOCKED", "Show your card");
  if (next == S_ENTER_PIN)  show("Enter PIN then #");
  if (next == S_ADMIN_CODE) show("Admin code then #");
  if (next == S_ADMIN_MENU) show("A:new PIN", "B:add card *:end");
  if (next == S_NEW_PIN)    show("New PIN (4-8)", "then press #");
  if (next == S_NEW_CARD)   show("Show new card");
}

void setLock(bool locked) {
  lockServo.write(locked ? 0 : 90);
  digitalWrite(RED, locked);
  digitalWrite(GREEN, !locked);
}

bool doorOpen() { return digitalRead(DOOR) == HIGH; }

void unlock(const char *why) {
  fails = level = 0;
  alarmOn = false;
  noTone(BUZZER);
  setLock(false);
  go(S_OPEN);
  closedAt = millis();
  show("WELCOME", "Door unlocked");
  tone(BUZZER, 1500, 150);
  logEvent(why);
}

void deny() {
  logEvent("Access denied");
  tone(BUZZER, 300, 500);
  if (++fails < 3) {
    show("ACCESS DENIED");
    delay(800);
    go(S_IDLE);
  } else {
    fails = 0;
    if (level < 4) level++;              // 30, 60, 120, 240 seconds
    go(S_BLOCKED);
    show("Too many tries", "Please wait");
    logEvent("Lockout started");
    Serial1.println("LOCKOUT");
  }
}

void savePin(const String &p) {
  pin = p;
  for (byte i = 0; i < 9; i++)
    EEPROM.update(A_PIN + i, i < p.length() ? p[i] : 0);
}

void loadSettings() {
  if (EEPROM.read(A_MAGIC) != MAGIC) {   // first start
    EEPROM.update(A_COUNT, 0);
    savePin("1234");
    EEPROM.update(A_MAGIC, MAGIC);
  }
  pin = "";
  for (byte i = 0; i < 8; i++) {
    char c = EEPROM.read(A_PIN + i);
    if (!c) break;
    pin += c;
  }
}

bool knownCard(const byte *uid) {
  for (byte n = 0; n < EEPROM.read(A_COUNT); n++) {
    byte same = 0;
    for (byte i = 0; i < 4; i++)
      if (EEPROM.read(A_CARDS + n * 4 + i) == uid[i]) same++;
    if (same == 4) return true;
  }
  return false;
}

void addCard(const byte *uid) {
  byte n = EEPROM.read(A_COUNT);
  if (knownCard(uid)) { show("Card already", "saved"); }
  else if (n >= MAX_CARDS) { show("Card memory full"); }
  else {
    for (byte i = 0; i < 4; i++) EEPROM.update(A_CARDS + n * 4 + i, uid[i]);
    EEPROM.update(A_COUNT, n + 1);
    show("Card saved");
    logEvent("New card added");
  }
  delay(1000);
  go(S_ADMIN_MENU);
}

void handleCard() {
  if (state != S_IDLE && state != S_NEW_CARD) return;
  if (!rfid.PICC_IsNewCardPresent() || !rfid.PICC_ReadCardSerial()) return;
  if (state == S_NEW_CARD) addCard(rfid.uid.uidByte);
  else if (knownCard(rfid.uid.uidByte)) go(S_ENTER_PIN);
  else deny();
  rfid.PICC_HaltA();
}

void handleKey(char k) {
  if (state == S_BLOCKED || state == S_OPEN || state == S_NEW_CARD) {
    if (state == S_NEW_CARD && k == '*') go(S_ADMIN_MENU);
    return;
  }
  tone(BUZZER, 1000, 30);
  since = millis();

  if (state == S_IDLE) { if (k == 'A') go(S_ADMIN_CODE); return; }
  if (state == S_ADMIN_MENU) {
    if (k == 'A') go(S_NEW_PIN);
    if (k == 'B') go(S_NEW_CARD);
    if (k == '*') go(S_IDLE);
    return;
  }
  if (k == '*') { go(S_IDLE); return; }
  if (k != '#') {
    if (isDigit(k) && input.length() < 8) {
      input += k;
      lcd.setCursor(input.length() - 1, 1);
      lcd.print('*');
    }
    return;
  }
  if (state == S_ENTER_PIN) {
    if (input == pin) unlock("Card and PIN accepted");
    else deny();
  } else if (state == S_ADMIN_CODE) {
    if (input == MASTER) { fails = 0; go(S_ADMIN_MENU); }
    else deny();
  } else if (state == S_NEW_PIN) {
    if (input.length() >= 4) { savePin(input); show("PIN changed"); logEvent("PIN changed"); }
    else show("Too short");
    delay(1000);
    go(S_ADMIN_MENU);
  }
}

void setup() {
  Serial.begin(9600);
  Serial1.begin(9600);                  // TX1 (pin 18) to ESP32 for phone alerts
  pinMode(BUTTON, INPUT_PULLUP);
  pinMode(DOOR, INPUT_PULLUP);
  pinMode(GREEN, OUTPUT);
  pinMode(RED, OUTPUT);
  pinMode(BUZZER, OUTPUT);
  lockServo.attach(SERVO_PIN);
  SPI.begin();
  rfid.PCD_Init();
  lcd.init();
  lcd.backlight();
  loadSettings();
  setLock(true);
  go(S_IDLE);
  logEvent("System ready");
}

void loop() {
  unsigned long now = millis();
  char k = keypad.getKey();
  if (k) handleKey(k);
  handleCard();

  if (state != S_OPEN && digitalRead(BUTTON) == LOW) unlock("Exit button (inside)");

  if (state != S_OPEN && doorOpen() && !alarmOn) {
    alarmOn = true;
    logEvent("ALARM: door forced open");
    Serial1.println("ALARM");
  }
  if (alarmOn) tone(BUZZER, (now / 300) % 2 ? 2000 : 900);

  if (state == S_OPEN) {
    if (doorOpen()) {
      closedAt = now;
      if (now - since > 20000 && (now / 500) % 2) tone(BUZZER, 1800, 100);
    } else if (now - closedAt > 5000) {  // closed for 5 s: lock
      setLock(true);
      logEvent("Door locked");
      go(S_IDLE);
    }
  }

  if (state == S_BLOCKED && now - since > (30000UL << (level - 1))) go(S_IDLE);

  bool typing = state != S_IDLE && state != S_OPEN && state != S_BLOCKED;
  if (typing && now - since > 15000) go(S_IDLE);   // timeout
}
