// He thong bai do xe thong minh ESP32
// Chuc nang: RFID, Servo, LCD I2C, PCF8574, MQ135, Flame, Google Sheets (Da xoa VIP & Grace Period)

#include <Arduino.h>
#include <WiFi.h>
#include <ESPAsyncWebServer.h>
#include <AsyncTCP.h>
#include <ArduinoJson.h>
#include <Wire.h>
#include <SPI.h>
#include <ESP32Servo.h>
#include <MFRC522.h>
#include <LiquidCrystal_I2C.h>
#include <Preferences.h>
#include <HTTPClient.h>
#include <WiFiClientSecure.h>
#include "index.h"

// --- Cau hinh mang va API ---
const char* WIFI_SSID = "Free Wifi";
const char* WIFI_PASS = "11111111";
const char* GAS_URL = "https://script.google.com/macros/s/AKfycbwIDpkZBaxjhGCf4s--X3-WsA1oSjmReZOA-kC5VEf8_SmOTeH4GWU0pAt7MaLAjaGliQ/exec";

// --- Dinh nghia chan (Pins) ---
#define PIN_SERVO_IN    14
#define PIN_SERVO_OUT   27
#define PIN_BUZZER      33
#define PIN_LED         32
#define PIN_MQ135       34
#define PIN_FLAME       35
#define SDA_PIN         21
#define SCL_PIN         22
#define SPI_MISO        19
#define SPI_MOSI        23
#define SPI_SCK         18
#define SS_IN           4
#define RST_IN          16
#define SS_OUT          17
#define RST_OUT         5

// --- Dia chi I2C ---
#define ADDR_LCD       0x21
#define ADDR_PCF_SLOT  0x20
#define ADDR_PCF_GATE  0x27

// --- Bit cua PCF Gate ---
#define B_IN1           0
#define B_IN2           2
#define B_OUT1          1
#define B_OUT2          3

// --- Thong so he thong ---
#define TOTAL_SLOTS        8
#define SERVO_OPEN_DEG    90
#define SERVO_CLOSE_DEG    0
#define RATE_PER_MIN     100
#define MIN_FEE_MIN        1
#define MAX_RECORDS        8
#define MAX_TX            20

#define MASTER_CARD_IN  "D4A32B07"
#define MASTER_CARD_OUT "D4A32B07"

// --- Thoi gian delay (ms) ---
#define T_SAFETY          300
#define T_SENSOR          250
#define T_LCD             900
#define T_WS              600
#define T_RFID_POLL       150
#define T_RFID_WATCHDOG 30000
#define T_WAIT_CARD     10000
#define T_GATE_OPEN     25000
#define T_GATE_OPEN_ABS 90000
#define T_GATE_CLOSE     2000
#define T_GATE_CLOSE_MAX 8000
#define T_DEBOUNCE_UID   2000
#define T_WIFI_RETRY    30000
#define T_CLOSE_DELAY    1000
#define T_MASTER_OPEN  300000UL
#define T_BEEP_ON         120
#define T_BEEP_OFF         80
#define T_FIRE_WAIT     30000  // Thoi gian cho sau khi het chay (30s)

enum GateState : uint8_t {
  GATE_IDLE      = 0,
  GATE_WAIT_CARD = 1,
  GATE_OPEN      = 2,
  GATE_CLOSING   = 3
};

struct ParkRecord {
  char uid[12];
  unsigned long entryMs;
  bool active;
};

struct Transaction {
  char uid[12];
  uint32_t minutes;
  uint32_t fee;
  uint32_t epochSec;
  bool isEntry;
};

const char* VALID_CARDS[] = { "BE781407", "33BF3C2A", "9361E327", "138FEE27","E3A0D927","D370EE27"," F3B9DE27" };
const int NUM_CARDS = sizeof(VALID_CARDS) / sizeof(VALID_CARDS[0]);

// --- Bien toan cuc ---
AsyncWebServer server(80);
AsyncWebSocket ws("/ws");
Servo servoIN, servoOUT;
MFRC522 rfidIN(SS_IN, RST_IN);
MFRC522 rfidOUT(SS_OUT, RST_OUT);
LiquidCrystal_I2C lcd(ADDR_LCD, 16, 2);
Preferences prefs;

bool slotOccupied[TOTAL_SLOTS] = {};
int freeSlots = TOTAL_SLOTS;
int occupiedSW = 0;

bool fireAlarm = false;
bool fireWaiting = false;      // Trang thai dang cho 30s sau khi het chay
unsigned long fireEndedMs = 0; // Thoi diem danh dau het chay
int smokeValue = 0;
int smokePct = 0;
bool flameOn = false;

bool jamActiveIN  = false;
bool jamActiveOUT = false;

bool masterModeIN  = false;
bool masterModeOUT = false;
unsigned long masterModeINMs  = 0;
unsigned long masterModeOUTMs = 0;

int pendingEntries = 0;
char pendingUIDs[MAX_RECORDS][12] = {};
uint16_t pendingHead = 0;
uint16_t pendingTail = 0;

int pendingExits = 0;
char pendingExitUIDs[MAX_RECORDS][12] = {};
uint16_t pendingExitHead = 0;
uint16_t pendingExitTail = 0;

GateState stateIN = GATE_IDLE;
bool inSeenIN2 = false;
char inUID[12] = "";
unsigned long inStateMs = 0;
unsigned long inRFID_Ms = 0;
bool inPendingClose = false;
unsigned long inCloseDelayMs = 0;
unsigned long inOpenAbsMs = 0;
unsigned long inClosingStartMs = 0;

GateState stateOUT = GATE_IDLE;
bool outSeenOUT2 = false;
char outUID[12] = "";
unsigned long outStateMs = 0;
unsigned long outRFID_Ms = 0;
bool outPendingClose = false;
unsigned long outCloseDelayMs = 0;
unsigned long outOpenAbsMs = 0;
unsigned long outClosingStartMs = 0;

char lastUID_IN[12]  = "";
unsigned long lastUID_IN_Ms  = 0;
unsigned long lastErr_IN_Ms  = 0;

char lastUID_OUT[12] = "";
unsigned long lastUID_OUT_Ms = 0;
unsigned long lastErr_OUT_Ms = 0;

ParkRecord  parkRecords[MAX_RECORDS] = {};
Transaction transactions[MAX_TX]     = {};
int txHead  = 0;
int txCount = 0;

unsigned long tSafety      = 0;
unsigned long tSensor      = 0;
unsigned long tLCD         = 0;
unsigned long tWS          = 0;
unsigned long tWifiRetry   = 0;
unsigned long tRfidWatchdog = 0;

unsigned long lcdLockUntilIN  = 0;
unsigned long lcdLockUntilOUT = 0;

int beepRemain = 0;
bool beepState = false;
unsigned long beepNextMs = 0;
bool beepJamActive = false;

unsigned long lastAlarmBlinkMs = 0;
bool alarmLedState = false;

// --- Khai bao ham ---
void checkSafety(); void updateSlots(); void handleGateIN(); void handleGateOUT();
void handleMasterTimeout(); void updateLCD(); void sendWS();
void openGateIN(); void openGateOUT(); void forceCloseIN(); void forceCloseOUT();
void activateMasterIN(); void deactivateMasterIN(bool safeCheck);
void activateMasterOUT(); void deactivateMasterOUT(bool safeCheck);
void activateAlarm(); void deactivateAlarm();
void recordEntry(const char* uid); void recordExit(const char* uid);
void addTransaction(const char* uid, uint32_t minutes, uint32_t fee, bool isEntry);
bool isValidCard(const char* uid); bool isMasterCard(const char* uid);
bool isAlreadyInside(const char* uid); bool isPendingEntry(const char* uid); bool isPendingExit(const char* uid);
void cancelPendingEntry(const char* uid); void resetGateIN(bool fullReset); void resetGateOUT(bool fullReset);
bool parkingFull(); bool readPCF(uint8_t addr, uint8_t &out); String getUID(MFRC522 &r);
void lcdLine(uint8_t row, const char* text);
void lcdShowIN(const char* l1, const char* l2, uint32_t holdMs = 2000);
void lcdShowOUT(const char* l1, const char* l2, uint32_t holdMs = 2000);
void lcdShowBoth(const char* l0, const char* l1);
String buildJSON();
void onWSEvent(AsyncWebSocket*, AsyncWebSocketClient*, AwsEventType, void*, uint8_t*, size_t);
void setupAdminAPI(); void setupWiFi(); void setupWeb();
void beepAsync(int times); void beepJamOn(); void beepJamOff(); void tickBeep();
void checkRfidHealth(); void sendToGoogleSheet(const char* uid, uint32_t min, uint32_t fee, bool isEntry);
void saveRecordsToNVS(); void loadRecordsFromNVS(); void taskSendSheet(void* pvParameters);

// --- Setup ---
void setup() {
  pinMode(PIN_BUZZER, OUTPUT);
  pinMode(PIN_LED, OUTPUT);
  pinMode(PIN_FLAME, INPUT);
  digitalWrite(PIN_BUZZER, LOW);
  digitalWrite(PIN_LED, LOW);

  Wire.begin(SDA_PIN, SCL_PIN);
  lcd.init();
  lcd.backlight();
  lcdLine(0, "KHOI DONG...");
  lcdLine(1, "Vui long doi...");

  ESP32PWM::allocateTimer(0);
  ESP32PWM::allocateTimer(1);
  servoIN.setPeriodHertz(50);
  servoIN.attach(PIN_SERVO_IN, 500, 2400);
  servoIN.write(SERVO_CLOSE_DEG);

  servoOUT.setPeriodHertz(50);
  servoOUT.attach(PIN_SERVO_OUT, 500, 2400);
  servoOUT.write(SERVO_CLOSE_DEG);

  SPI.begin(SPI_SCK, SPI_MISO, SPI_MOSI);
  rfidIN.PCD_Init();
  rfidOUT.PCD_Init();

  loadRecordsFromNVS();
  setupWiFi();
  setupWeb();

  lcdLine(0, "San sang! IP:");
  lcdLine(1, WiFi.localIP().toString().c_str());
  delay(2000);
}

// --- Vong lap chinh ---
void loop() {
  unsigned long now = millis();

  if (now - tSafety >= T_SAFETY)  { tSafety = now; checkSafety(); }
  if (now - tSensor >= T_SENSOR)  { tSensor = now; updateSlots(); }

  // Logic xu ly cho 30s sau khi het chay
  if (fireWaiting) {
    if (now - fireEndedMs >= T_FIRE_WAIT) {
      fireWaiting = false;
      deactivateAlarm();
    }
  }

  // Chi cho phep hoat dong khi khong chay va khong trong thoi gian cho 30s
  if (!fireAlarm && !fireWaiting) {
    handleGateIN();
    handleGateOUT();
    handleMasterTimeout();
  } else {
    if (now - lastAlarmBlinkMs >= 300) {
      lastAlarmBlinkMs = now;
      alarmLedState = !alarmLedState;
      digitalWrite(PIN_LED, alarmLedState ? HIGH : LOW);
    }
  }

  if (now - tLCD >= T_LCD) { tLCD = now; updateLCD(); }
  if (now - tWS  >= T_WS)  { tWS  = now; sendWS(); }

  if (WiFi.getMode() == WIFI_STA && WiFi.status() != WL_CONNECTED) {
    if (now - tWifiRetry >= T_WIFI_RETRY) {
      tWifiRetry = now;
      WiFi.disconnect();
      WiFi.begin(WIFI_SSID, WIFI_PASS);
    }
  }

  if (now - tRfidWatchdog >= T_RFID_WATCHDOG) {
    tRfidWatchdog = now;
    checkRfidHealth();
  }

  tickBeep();
  ws.cleanupClients();
}

// --- Cac ham xu ly ---
void checkSafety() {
  smokeValue = analogRead(PIN_MQ135);
  smokePct   = (smokeValue * 100) / 4095;
  int flameRaw = analogRead(PIN_FLAME);
  flameOn      = (flameRaw < 2000);

  bool danger = (smokePct > 43 || flameOn);
  
  if (danger) {
    if (!fireAlarm) { 
      fireAlarm = true;  
      fireWaiting = false; // Huy bo dem thoi gian neu dang cho ma co chay lai
      activateAlarm(); 
    }
  } else {
    // Khi het nguy hiem nhung van dang bao dong
    if (fireAlarm) { 
      fireAlarm = false; 
      fireWaiting = true;      // Chuyen sang trang thai cho 30s
      fireEndedMs = millis();  // Danh dau thoi gian het chay
      
      lcdLine(0, " DA HET NGUY HIEM");
      lcdLine(1, " Dang doi 30s... ");
    }
  }
}

void activateAlarm() {
  beepJamOff();
  masterModeIN = masterModeOUT = false;
  digitalWrite(PIN_BUZZER, HIGH);
  servoIN.write(SERVO_OPEN_DEG);
  servoOUT.write(SERVO_OPEN_DEG);
  lcdLine(0, "*PHAT HIEN CHAY*");
  lcdLine(1, "THOAT HIEM NGAY!");
}

void deactivateAlarm() {
  digitalWrite(PIN_BUZZER, LOW);
  digitalWrite(PIN_LED, LOW);
  alarmLedState = false;
  servoIN.write(SERVO_CLOSE_DEG);
  servoOUT.write(SERVO_CLOSE_DEG);
  resetGateIN(true);
  resetGateOUT(true);
  beepJamActive = false;
  
  lcdLine(0, " HE THONG TRO ");
  lcdLine(1, " LAI BINH THUONG");
  delay(1500);
}

bool isMasterCard(const char* uid) {
  return (strcmp(uid, MASTER_CARD_IN) == 0);
}

void activateMasterIN() {
  masterModeIN  = true;
  masterModeINMs = millis();
  beepJamOff();
  jamActiveIN = false;
  resetGateIN(true);
  openGateIN();
  stateIN     = GATE_OPEN;
  inStateMs   = inOpenAbsMs = millis();
  lcdShowIN(" [CHU QUAN] MO  ", "    CONG VAO    ", 3000);
}

void deactivateMasterIN(bool safeCheck) {
  uint8_t g = 0xFF;
  readPCF(ADDR_PCF_GATE, g);
  if (safeCheck && (!((g >> B_IN1) & 1) || !((g >> B_IN2) & 1))) {
    beepAsync(3);
    lcdShowIN(" DANG CO XE!    ", " Khong the dong ", 2000);
    return;
  }
  masterModeIN = false;
  forceCloseIN();
  lcdShowIN("[CHU QUAN] DONG ", "    CONG VAO    ", 2000);
}

void activateMasterOUT() {
  masterModeOUT  = true;
  masterModeOUTMs = millis();
  beepJamOff();
  jamActiveOUT = false;
  resetGateOUT(true);
  openGateOUT();
  stateOUT     = GATE_OPEN;
  outStateMs   = outOpenAbsMs = millis();
  lcdShowOUT(" [CHU QUAN] MO  ", "    CONG RA     ", 3000);
}

void deactivateMasterOUT(bool safeCheck) {
  uint8_t g = 0xFF;
  readPCF(ADDR_PCF_GATE, g);
  if (safeCheck && (!((g >> B_OUT1) & 1) || !((g >> B_OUT2) & 1))) {
    beepAsync(3);
    lcdShowOUT(" DANG CO XE!    ", " Khong the dong ", 2000);
    return;
  }
  masterModeOUT = false;
  forceCloseOUT();
  lcdShowOUT("[CHU QUAN] DONG ", "    CONG RA     ", 2000);
}

void handleMasterTimeout() {
  unsigned long now = millis();
  if (masterModeIN  && (now - masterModeINMs  >= T_MASTER_OPEN)) deactivateMasterIN(false);
  if (masterModeOUT && (now - masterModeOUTMs >= T_MASTER_OPEN)) deactivateMasterOUT(false);
}

void resetGateIN(bool fullReset) {
  stateIN = GATE_IDLE;
  inSeenIN2 = inPendingClose = false;
  jamActiveIN = false;
  inStateMs = inOpenAbsMs = inClosingStartMs = 0;
  if (fullReset) {
    pendingEntries = pendingHead = pendingTail = 0;
    memset(inUID, 0, sizeof(inUID));
  }
}

void resetGateOUT(bool fullReset) {
  stateOUT = GATE_IDLE;
  outSeenOUT2 = outPendingClose = false;
  jamActiveOUT = false;
  outStateMs = outOpenAbsMs = outClosingStartMs = 0;
  if (fullReset) {
    pendingExits = pendingExitHead = pendingExitTail = 0;
    memset(outUID, 0, sizeof(outUID));
  }
}

void forceCloseIN() {
  servoIN.write(SERVO_CLOSE_DEG);
  resetGateIN(true);
  beepJamOff();
}

void forceCloseOUT() {
  servoOUT.write(SERVO_CLOSE_DEG);
  resetGateOUT(true);
  beepJamOff();
}

void updateSlots() {
  uint8_t data = 0xFF;
  if (!readPCF(ADDR_PCF_SLOT, data)) return;
  int freeCount = 0;
  for (int i = 0; i < TOTAL_SLOTS; i++) {
    slotOccupied[i] = !((data >> i) & 0x01);
    if (!slotOccupied[i]) freeCount++;
  }
  freeSlots = freeCount;
}

bool parkingFull() {
  return (freeSlots == 0 || occupiedSW + pendingEntries >= TOTAL_SLOTS);
}

bool isAlreadyInside(const char* uid) {
  for (int i = 0; i < MAX_RECORDS; i++) {
    if (parkRecords[i].active && strcmp(parkRecords[i].uid, uid) == 0) return true;
  }
  return false;
}

bool isPendingEntry(const char* uid) {
  for (int i = 0; i < pendingEntries; i++) {
    if (strcmp(pendingUIDs[(pendingHead + i) % MAX_RECORDS], uid) == 0) return true;
  }
  return false;
}

bool isPendingExit(const char* uid) {
  for (int i = 0; i < pendingExits; i++) {
    if (strcmp(pendingExitUIDs[(pendingExitHead + i) % MAX_RECORDS], uid) == 0) return true;
  }
  return false;
}

void cancelPendingEntry(const char* uid) {
  for (int i = 0; i < pendingEntries; i++) {
    uint16_t idx = (pendingHead + i) % MAX_RECORDS;
    if (strcmp(pendingUIDs[idx], uid) != 0) continue;
    for (int j = i; j < pendingEntries - 1; j++) {
      uint16_t cur  = (pendingHead + j)     % MAX_RECORDS;
      uint16_t next = (pendingHead + j + 1) % MAX_RECORDS;
      strlcpy(pendingUIDs[cur], pendingUIDs[next], 12);
    }
    pendingEntries--;
    if (pendingTail > 0) pendingTail--;
    return;
  }
}

void lcdLine(uint8_t row, const char* text) {
  lcd.setCursor(0, row);
  int col = 0;
  for (int i = 0; text[i] != '\0'; i++) {
    uint8_t c = (uint8_t)text[i];
    if (c >= 0x80) continue;
    if (col >= 16) break;
    lcd.write(c);
    col++;
  }
  while (col < 16) { lcd.write(' '); col++; }
}

bool bothGatesActive() {
  return (stateIN  != GATE_IDLE && stateIN  != GATE_CLOSING) &&
         (stateOUT != GATE_IDLE && stateOUT != GATE_CLOSING);
}

void lcdShowIN(const char* l1, const char* l2, uint32_t holdMs) {
  lcdLockUntilIN = millis() + holdMs;
  if (bothGatesActive()) {
    lcdLine(0, l1);
  } else {
    lcdLine(0, l1);
    lcdLine(1, l2);
  }
}

void lcdShowOUT(const char* l1, const char* l2, uint32_t holdMs) {
  lcdLockUntilOUT = millis() + holdMs;
  if (bothGatesActive()) {
    lcdLine(1, l1);
  } else {
    lcdLine(0, l1);
    lcdLine(1, l2);
  }
}

void lcdShowBoth(const char* l0, const char* l1) {
  lcdLine(0, l0);
  lcdLine(1, l1);
}

void updateLCD() {
  if (fireAlarm || stateIN != GATE_IDLE || stateOUT != GATE_IDLE) return;
  if (millis() < lcdLockUntilIN || millis() < lcdLockUntilOUT) return;

  char l1[17], l2[17];
  if (smokePct >= 20 && smokePct <= 43 && !flameOn) {
    snprintf(l1, sizeof(l1), "PHAT HIEN KHOI!!");
    snprintf(l2, sizeof(l2), "                ");
  } else {

    char slotMap[TOTAL_SLOTS * 2]; 
    for (int i = 0; i < TOTAL_SLOTS; i++) {
      slotMap[i * 2] = slotOccupied[i] ? 'X' : ('1' + i);
      if (i < TOTAL_SLOTS - 1) {
        slotMap[i * 2 + 1] = '|';
      }
    }
    slotMap[TOTAL_SLOTS * 2 - 1] = '\0';
    snprintf(l1, sizeof(l1), "%s", slotMap);
    // --- KẾT THÚC LOGIC SLOT MAP MỚI ---

    if (parkingFull()) {
      snprintf(l2, sizeof(l2), "Trong: 0/%d [DAY]", TOTAL_SLOTS);
    } else {
      snprintf(l2, sizeof(l2), "Trong: %d/%d      ", freeSlots, TOTAL_SLOTS);
    }
  }
  lcdShowBoth(l1, l2);
}

// --- Xu ly the va cong vao ---
void handleGateIN() {
  unsigned long now = millis();
  uint8_t gateRaw = 0xFF;
  readPCF(ADDR_PCF_GATE, gateRaw);

  bool in1 = !((gateRaw >> B_IN1) & 1);
  bool in2 = !((gateRaw >> B_IN2) & 1);

  if (in1 && parkingFull()) {
    if (now >= lcdLockUntilIN) {
      beepAsync(1);
      lcdShowIN("   BAI DA DAY   ", "Khong nhan xe   ", 3000);
    }
    return;
  }

  String currentUidIN = "";

  if (now - inRFID_Ms >= T_RFID_POLL && now >= lcdLockUntilIN) {
    if (rfidIN.PICC_IsNewCardPresent()) {
      if (rfidIN.PICC_ReadCardSerial()) {
        currentUidIN = getUID(rfidIN);
        rfidIN.PICC_HaltA();
        rfidIN.PCD_StopCrypto1();
        inRFID_Ms = now;
        if (isMasterCard(currentUidIN.c_str())) {
          if (masterModeIN || stateIN == GATE_OPEN) deactivateMasterIN(true);
          else activateMasterIN();
          currentUidIN = "";
        }
      } else {
        if (now - lastErr_IN_Ms > 2000) {
          beepAsync(3);
          lcdShowIN("  LOI DOC THE  ", "Vui long thu lai", 2000);
          lastErr_IN_Ms = now;
        }
        inRFID_Ms = now;
      }
    }
  }

  if (masterModeIN) return;
  
  if (currentUidIN != "") {
    if (strcmp(currentUidIN.c_str(), lastUID_IN) == 0 && (now - lastUID_IN_Ms < T_DEBOUNCE_UID)) {
      // debounce: bo qua
    } else if (!isValidCard(currentUidIN.c_str())) {
      if (stateIN == GATE_OPEN && in1) jamActiveIN = true;
      beepAsync(4);
      lcdShowIN("THE KHONG HOP LE", "Vui long thu lai", 3000);
    } else if (isAlreadyInside(currentUidIN.c_str()) && !isPendingEntry(currentUidIN.c_str())) {
      beepAsync(2);
      lcdShowIN(" XE DA TRONG BAI", currentUidIN.c_str(), 3000);
    } else if (isPendingEntry(currentUidIN.c_str())) {
      beepAsync(1);
      lcdShowIN("DA XAC NHAN THE", " Moi di chuyen  ", 2500);
    } else if (parkingFull()) {
      beepAsync(1);
      lcdShowIN("   BAI DA DAY   ", "Khong nhan xe   ", 3000);
    } else {
      strlcpy(lastUID_IN, currentUidIN.c_str(), sizeof(lastUID_IN));
      lastUID_IN_Ms = now;
      strlcpy(pendingUIDs[pendingTail % MAX_RECORDS], currentUidIN.c_str(), 12);
      pendingTail++;
      pendingEntries++;

      if (stateIN == GATE_OPEN) {
        inStateMs = now;
        beepAsync(1);
        lcdShowIN("  XE TIEP THEO  ", currentUidIN.c_str(), 1500);
      } else {
        beepAsync(2);
        openGateIN();
        lcdShowIN(" Moi di chuyen  ", currentUidIN.c_str(), 2000);
        stateIN = GATE_OPEN;
        inStateMs = now;
        if (inOpenAbsMs == 0) inOpenAbsMs = now;
        inPendingClose = false;
      }
    }
    currentUidIN = "";
  }

  switch (stateIN) {
    case GATE_IDLE:
      if (in1) {
        stateIN = GATE_WAIT_CARD;
        inStateMs = inRFID_Ms = now;
        inSeenIN2 = inPendingClose = false;
        inOpenAbsMs = 0;
        memset(inUID, 0, sizeof(inUID));
        if (now >= lcdLockUntilIN) lcdShowIN("  [CONG VAO]    ", " Moi quet the", 0);
      }
      break;

    case GATE_WAIT_CARD:
      if (!in1 || (now - inStateMs > T_WAIT_CARD)) {
        if (now - inStateMs > T_WAIT_CARD)
          lcdShowIN("  DANG CHO THE  ", "  Moi quet the  ", 2000);
        stateIN = GATE_IDLE;
      }
      break;

    case GATE_OPEN:
      if (inOpenAbsMs > 0 && (now - inOpenAbsMs > T_GATE_OPEN_ABS)) {
        if (!in1 && !in2) {
          if (pendingEntries > 0) { pendingEntries = 0; pendingHead = pendingTail; }
          servoIN.write(SERVO_CLOSE_DEG);
          stateIN = GATE_CLOSING;
          inStateMs = inClosingStartMs = now;
          break;
        }
        if (!jamActiveIN) {
          jamActiveIN = true;
          beepJamOn();
          lcdShowIN("MOI XE DI CHUYEN", "                ", 3000);
        }
      }

      if (jamActiveIN && !in1 && !in2) {
        beepJamOff();
        jamActiveIN = false;
        inStateMs = now;
        if (pendingEntries == 0 && !inPendingClose) {
          inPendingClose = true;
          inCloseDelayMs = now;
        }
      }

      if (in2) inSeenIN2 = true;

      if (inSeenIN2 && !in2) {
        if (pendingEntries > 0) {
          recordEntry(pendingUIDs[pendingHead % MAX_RECORDS]);
          pendingHead++;
          pendingEntries--;
        }
        inSeenIN2 = false;
        if (pendingEntries > 0) {
          inPendingClose = false;
          lcdShowIN("  XE TIEP THEO  ", "  moi di tiep  ", 1500);
          inStateMs = now;
        } else {
          inPendingClose = true;
          inCloseDelayMs = now;
          lcdShowIN("  XE DA VAO BAI ", "                ", 2500);
        }
        break;
      }

      if (inPendingClose) {
        if (jamActiveIN) break;
        if (pendingEntries > 0) {
          inPendingClose = false;
        } else if (now - inCloseDelayMs >= T_CLOSE_DELAY) {
          inPendingClose = false;
          if (in1 || in2) {
            jamActiveIN = true; // Giữ an toàn, coi như có vật cản, bỏ báo bám đuôi
          } else {
            servoIN.write(SERVO_CLOSE_DEG);
            stateIN = GATE_CLOSING;
            inStateMs = inClosingStartMs = now;
          }
        }
      }

      if (!inPendingClose && !jamActiveIN && (now - inStateMs > T_GATE_OPEN)) {
        if (pendingEntries > 0) { pendingEntries = 0; pendingHead = pendingTail; }
        servoIN.write(SERVO_CLOSE_DEG);
        stateIN = GATE_CLOSING;
        inStateMs = inClosingStartMs = now;
      }
      break;

    case GATE_CLOSING:
      if (in1 || in2) {
        openGateIN();
        stateIN = GATE_OPEN;
        inStateMs = now;
        inPendingClose = false;
        if (pendingEntries <= 0) {
          jamActiveIN = true;
          inSeenIN2 = false; // Chỉ mở lại cổng để an toàn, bỏ báo bám đuôi
        }
        break;
      }
      if (now - inClosingStartMs >= T_GATE_CLOSE_MAX) inSeenIN2 = false;
      if (now - inStateMs >= T_GATE_CLOSE && !inSeenIN2) {
        resetGateIN(true);
        if (!beepJamActive) digitalWrite(PIN_BUZZER, LOW);
      }
      break;
  }
}

// --- Xu ly the va cong ra ---
void handleGateOUT() {
  unsigned long now = millis();
  uint8_t gateRaw = 0xFF;
  readPCF(ADDR_PCF_GATE, gateRaw);

  bool out1 = !((gateRaw >> B_OUT1) & 1);
  bool out2 = !((gateRaw >> B_OUT2) & 1);

  String currentUidOUT = "";

  if (now - outRFID_Ms >= T_RFID_POLL && now >= lcdLockUntilOUT) {
    if (rfidOUT.PICC_IsNewCardPresent()) {
      if (rfidOUT.PICC_ReadCardSerial()) {
        currentUidOUT = getUID(rfidOUT);
        rfidOUT.PICC_HaltA();
        rfidOUT.PCD_StopCrypto1();
        outRFID_Ms = now;
        if (isMasterCard(currentUidOUT.c_str())) {
          if (masterModeOUT || stateOUT == GATE_OPEN) deactivateMasterOUT(true);
          else activateMasterOUT();
          currentUidOUT = "";
        }
      } else {
        if (now - lastErr_OUT_Ms > 2000) {
          beepAsync(3);
          lcdShowOUT("  LOI DOC THE  ", "Vui long thu lai", 2000);
          lastErr_OUT_Ms = now;
        }
        outRFID_Ms = now;
      }
    }
  }

  if (masterModeOUT) return;

  if (currentUidOUT != "") {
    if (strcmp(currentUidOUT.c_str(), lastUID_OUT) == 0 && (now - lastUID_OUT_Ms < T_DEBOUNCE_UID)) {
      // debounce: bo qua
    } else if (!isValidCard(currentUidOUT.c_str())) {
      if (stateOUT == GATE_OPEN && out1) jamActiveOUT = true;
      beepAsync(4);
      lcdShowOUT("THE KHONG HOP LE", "Vui long thu lai", 3000);
    } else if (isPendingEntry(currentUidOUT.c_str())) {
      cancelPendingEntry(currentUidOUT.c_str());
      beepAsync(2);
      lcdShowOUT("  HUY VAO BAI   ", "  Da huy luot  ", 2500);
    } else if (!isAlreadyInside(currentUidOUT.c_str())) {
      beepAsync(2);
      lcdShowOUT(" XE CHUA VAO BAI", "Moi kiem tra lai", 3000);
    } else if (isPendingExit(currentUidOUT.c_str())) {
      beepAsync(1);
      lcdShowOUT("DA QUET THE     ", " Vui long cho   ", 2500);
    } else {
      strlcpy(lastUID_OUT, currentUidOUT.c_str(), sizeof(lastUID_OUT));
      lastUID_OUT_Ms = now;
      strlcpy(pendingExitUIDs[pendingExitTail % MAX_RECORDS], currentUidOUT.c_str(), 12);
      pendingExitTail++;
      pendingExits++;

      if (stateOUT == GATE_OPEN) {
        outStateMs = now;
        beepAsync(1);
        lcdShowOUT("  XE TIEP THEO  ", currentUidOUT.c_str(), 1500);
      } else {
        openGateOUT();
        beepAsync(2);
        lcdShowOUT("   MOI RA BAI   ", currentUidOUT.c_str(), 2000);
        stateOUT = GATE_OPEN;
        outStateMs = now;
        if (outOpenAbsMs == 0) outOpenAbsMs = now;
        outPendingClose = false;
      }
    }
    currentUidOUT = "";
  }

  switch (stateOUT) {
    case GATE_IDLE:
      if (out1) {
        stateOUT = GATE_WAIT_CARD;
        outStateMs = outRFID_Ms = now;
        outSeenOUT2 = outPendingClose = false;
        outOpenAbsMs = 0;
        memset(outUID, 0, sizeof(outUID));
        if (now >= lcdLockUntilOUT) lcdShowOUT("   [CONG RA]    ", " Moi quet the   ", 0);
      }
      break;

    case GATE_WAIT_CARD:
      if (!out1 || (now - outStateMs > T_WAIT_CARD)) {
        if (now - outStateMs > T_WAIT_CARD)
          lcdShowOUT("   DANG CHO THE  ", "Moi quet the", 2000);
        stateOUT = GATE_IDLE;
      }
      break;

    case GATE_OPEN:
      if (outOpenAbsMs > 0 && (now - outOpenAbsMs > T_GATE_OPEN_ABS)) {
        if (!out1 && !out2) {
          if (pendingExits > 0) { pendingExits = 0; pendingExitHead = pendingExitTail; }
          servoOUT.write(SERVO_CLOSE_DEG);
          stateOUT = GATE_CLOSING;
          outStateMs = outClosingStartMs = now;
          break;
        }
        if (!jamActiveOUT) {
          jamActiveOUT = true;
          beepJamOn();
          lcdShowOUT("MOI XE DI CHUYEN", outUID, 3000);
        }
      }

      if (jamActiveOUT && !out1 && !out2) {
        beepJamOff();
        jamActiveOUT = false;
        outStateMs = now;
        if (pendingExits == 0 && !outPendingClose) {
          outPendingClose = true;
          outCloseDelayMs = now;
        }
      }

      if (out2) outSeenOUT2 = true;

      if (outSeenOUT2 && !out2) {
        if (pendingExits > 0) {
          recordExit(pendingExitUIDs[pendingExitHead % MAX_RECORDS]);
          pendingExitHead++;
          pendingExits--;
        }
        outSeenOUT2 = false;
        if (pendingExits > 0) {
          outPendingClose = false;
          lcdShowOUT(" XE TIEP THEO   ", "   moi di tiep  ", 1500);
          outStateMs = now;
        } else {
          outPendingClose = true;
          outCloseDelayMs = now;
        }
        break;
      }

      if (outPendingClose) {
        if (jamActiveOUT) break;
        if (pendingExits > 0) {
          outPendingClose = false;
        } else if (now - outCloseDelayMs >= T_CLOSE_DELAY) {
          outPendingClose = false;
          if (out1 || out2) {
            jamActiveOUT = true; // Giữ an toàn, coi như có vật cản, bỏ báo bám đuôi
          } else {
            servoOUT.write(SERVO_CLOSE_DEG);
            stateOUT = GATE_CLOSING;
            outStateMs = outClosingStartMs = now;
          }
        }
      }

      if (!outPendingClose && !jamActiveOUT && (now - outStateMs > T_GATE_OPEN)) {
        if (pendingExits > 0) { pendingExits = 0; pendingExitHead = pendingExitTail; }
        servoOUT.write(SERVO_CLOSE_DEG);
        stateOUT = GATE_CLOSING;
        outStateMs = outClosingStartMs = now;
      }
      break;

    case GATE_CLOSING:
      if (out1 || out2) {
        openGateOUT();
        stateOUT = GATE_OPEN;
        outStateMs = now;
        outPendingClose = false;
        if (pendingExits <= 0) {
          jamActiveOUT = true;
          outSeenOUT2 = false; // Chỉ mở lại cổng để an toàn, bỏ báo bám đuôi
        }
        break;
      }
      if (now - outClosingStartMs >= T_GATE_CLOSE_MAX) outSeenOUT2 = false;
      if (now - outStateMs >= T_GATE_CLOSE && !outSeenOUT2) {
        resetGateOUT(true);
        if (!beepJamActive) digitalWrite(PIN_BUZZER, LOW);
      }
      break;
  }
}

// --- Luu du lieu vao va ra ---
void recordEntry(const char* uid) {
  for (int i = 0; i < MAX_RECORDS; i++) {
    if (!parkRecords[i].active) {
      strlcpy(parkRecords[i].uid, uid, sizeof(parkRecords[i].uid));
      parkRecords[i].entryMs = millis();
      parkRecords[i].active  = true;
      if (occupiedSW < TOTAL_SLOTS) occupiedSW++;
      if (strcmp(uid, lastUID_IN) == 0) lastUID_IN_Ms = 0;
      saveRecordsToNVS();
      return;
    }
  }
}

void recordExit(const char* uid) {
  for (int i = 0; i < MAX_RECORDS; i++) {
    if (parkRecords[i].active && strcmp(parkRecords[i].uid, uid) == 0) {
      unsigned long durationMs = millis() - parkRecords[i].entryMs;
      uint32_t minutes = (uint32_t)(durationMs / 60000UL);
      
      // Kiem tra muc phi toi thieu
      if (minutes < MIN_FEE_MIN) minutes = MIN_FEE_MIN;

      // Logic tinh tien moi: Khong co mien phi, tinh ngay tu phut dau tien
      uint32_t fee = minutes * RATE_PER_MIN;

      parkRecords[i].active = false;
      if (occupiedSW > 0) occupiedSW--;
      if (strcmp(uid, lastUID_OUT) == 0) lastUID_OUT_Ms = 0;

      saveRecordsToNVS();
      addTransaction(uid, minutes, fee, false);

      char l2[17];
      if (fee == 0) snprintf(l2, sizeof(l2), "%um [MIEN PHI]", minutes); // TH le neu phi la 0
      else snprintf(l2, sizeof(l2), "%um %uVND", minutes, fee);

      lcdShowOUT("THANH TOAN XONG ", l2, 3000);
      sendToGoogleSheet(uid, minutes, fee, false);
      return;
    }
  }
  addTransaction(uid, 0, 0, false);
  lcdShowOUT("   XE DA RA     ", " (Khong tich!)  ", 2000);
  beepAsync(3);
}

void addTransaction(const char* uid, uint32_t minutes, uint32_t fee, bool isEntry) {
  int idx = txHead % MAX_TX;
  strlcpy(transactions[idx].uid, uid, sizeof(transactions[idx].uid));
  transactions[idx].minutes  = minutes;
  transactions[idx].fee      = fee;
  transactions[idx].epochSec = (uint32_t)(millis() / 1000UL);
  transactions[idx].isEntry  = isEntry;
  txHead++;
  if (txCount < MAX_TX) txCount++;
}

void openGateIN()  { servoIN.write(SERVO_OPEN_DEG); }
void openGateOUT() { servoOUT.write(SERVO_OPEN_DEG); }

// Kiem tra the hop le (Da sua lai cho array string thuong)
bool isValidCard(const char* uid) {
  if (isMasterCard(uid)) return true;
  for (int i = 0; i < NUM_CARDS; i++) {
    if (strcmp(uid, VALID_CARDS[i]) == 0) return true;
  }
  return false;
}

bool readPCF(uint8_t addr, uint8_t &out) {
  Wire.requestFrom(addr, (uint8_t)1, true);
  unsigned long t = millis();
  while (!Wire.available()) {
    if (millis() - t > 3) return false;
  }
  out = Wire.read();
  return true;
}

String getUID(MFRC522 &r) {
  String s = "";
  for (byte i = 0; i < r.uid.size; i++) {
    if (r.uid.uidByte[i] < 0x10) s += "0";
    s += String(r.uid.uidByte[i], HEX);
  }
  s.toUpperCase();
  return s;
}

void checkRfidHealth() {
  if (rfidIN.PCD_GetAntennaGain() == 0)  { rfidIN.PCD_Reset();  rfidIN.PCD_Init(); }
  if (rfidOUT.PCD_GetAntennaGain() == 0) { rfidOUT.PCD_Reset(); rfidOUT.PCD_Init(); }
}

String buildJSON() {
  StaticJsonDocument<1600> doc;
  doc["f"]        = freeSlots;
  doc["t"]        = TOTAL_SLOTS;
  doc["occ"]      = occupiedSW;
  doc["fire"]     = fireAlarm;
  doc["smoke"]    = smokeValue;
  doc["flame"]    = flameOn;
  doc["stIN"]     = (int)stateIN;
  doc["stOUT"]    = (int)stateOUT;
  doc["wifi"]     = (WiFi.status() == WL_CONNECTED);
  doc["rssi"]     = WiFi.RSSI();
  doc["pIN"]      = pendingEntries;
  doc["pOUT"]     = pendingExits;
  doc["jamIN"]    = jamActiveIN;
  doc["jamOUT"]   = jamActiveOUT;
  doc["masterIN"] = masterModeIN;
  doc["masterOUT"]= masterModeOUT;
  doc["uptime"]   = (uint32_t)(millis() / 1000UL);

  JsonArray slots = doc.createNestedArray("slots");
  for (int i = 0; i < TOTAL_SLOTS; i++) slots.add(slotOccupied[i]);

  JsonArray sessions = doc.createNestedArray("sessions");
  uint32_t nowSec = (uint32_t)(millis() / 1000UL);
  for (int i = 0; i < MAX_RECORDS; i++) {
    if (!parkRecords[i].active) continue;
    JsonObject s = sessions.createNestedObject();
    s["uid"]  = parkRecords[i].uid;
    s["secs"] = nowSec - (uint32_t)(parkRecords[i].entryMs / 1000UL);
  }

  JsonArray tx = doc.createNestedArray("tx");
  for (int k = 0; k < txCount; k++) {
    int idx = ((txHead - 1 - k) % MAX_TX + MAX_TX) % MAX_TX;
    JsonObject o = tx.createNestedObject();
    o["uid"]   = transactions[idx].uid;
    o["min"]   = transactions[idx].minutes;
    o["fee"]   = transactions[idx].fee;
    o["ts"]    = transactions[idx].epochSec;
    o["entry"] = transactions[idx].isEntry;
  }

  String out;
  serializeJson(doc, out);
  return out;
}

void sendWS() {
  if (ws.count() == 0) return;
  ws.textAll(buildJSON());
}

void onWSEvent(AsyncWebSocket* s, AsyncWebSocketClient* c, AwsEventType t, void* a, uint8_t* d, size_t l) {
  if (t == WS_EVT_CONNECT) c->text(buildJSON());
}

void setupWiFi() {
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASS);
  lcdLine(0, "Ket noi WiFi...");
  lcdLine(1, WIFI_SSID);

  int tries = 0;
  while (WiFi.status() != WL_CONNECTED && tries++ < 30) delay(500);

  if (WiFi.status() != WL_CONNECTED) {
    WiFi.softAP("BaiDoXe_AP", "12345678");
    lcdLine(0, "AP: BaiDoXe_AP");
    lcdLine(1, WiFi.softAPIP().toString().c_str());
    delay(1500);
  }
}

void setupAdminAPI() {
  server.on("/api/admin", HTTP_GET, [](AsyncWebServerRequest* req) {
    String action = req->hasParam("action") ? req->getParam("action")->value() : "";
    String gate   = req->hasParam("gate")   ? req->getParam("gate")->value()   : "";

    if (action == "master_open") {
      if      (gate == "in")  { activateMasterIN();  req->send(200, "application/json", "{\"ok\":true}"); }
      else if (gate == "out") { activateMasterOUT(); req->send(200, "application/json", "{\"ok\":true}"); }
      else                      req->send(400, "application/json", "{\"ok\":false}");
      return;
    }
    if (action == "master_close") {
      if      (gate == "in")  { deactivateMasterIN(false);  req->send(200, "application/json", "{\"ok\":true}"); }
      else if (gate == "out") { deactivateMasterOUT(false); req->send(200, "application/json", "{\"ok\":true}"); }
      else                      req->send(400, "application/json", "{\"ok\":false}");
      return;
    }
    if (action == "clear_uid" && req->hasParam("uid")) {
      String uid = req->getParam("uid")->value();
      bool found = false;
      for (int i = 0; i < MAX_RECORDS; i++) {
        if (parkRecords[i].active && uid.equals(parkRecords[i].uid)) {
          parkRecords[i].active = false;
          if (occupiedSW > 0) occupiedSW--;
          found = true;
          break;
        }
      }
      if (found) { saveRecordsToNVS(); req->send(200, "application/json", "{\"ok\":true}"); }
      else         req->send(404, "application/json", "{\"ok\":false}");
    } else if (action == "clear_all") {
      memset(parkRecords, 0, sizeof(parkRecords));
      occupiedSW = 0;
      saveRecordsToNVS();
      req->send(200, "application/json", "{\"ok\":true}");
    } else if (action == "status") {
      req->send(200, "application/json", buildJSON());
    } else {
      req->send(400, "application/json", "{\"ok\":false}");
    }
  });
}

void setupWeb() {
  ws.onEvent(onWSEvent);
  server.addHandler(&ws);
  server.on("/", HTTP_GET, [](AsyncWebServerRequest* req) {
    req->send_P(200, "text/html", DASHBOARD_HTML);
  });
  server.on("/api", HTTP_GET, [](AsyncWebServerRequest* req) {
    AsyncWebServerResponse* res = req->beginResponse(200, "application/json", buildJSON());
    res->addHeader("Access-Control-Allow-Origin", "*");
    req->send(res);
  });
  setupAdminAPI();
  server.begin();
}

// --- Coi chip ---
void beepAsync(int times) {
  if (beepJamActive) return;
  beepRemain  = times * 2;
  beepState   = true;
  beepNextMs  = millis();
  digitalWrite(PIN_BUZZER, HIGH);
}

void beepJamOn() {
  beepJamActive = true;
  beepRemain    = 0;
  digitalWrite(PIN_BUZZER, HIGH);
}

void beepJamOff() {
  beepJamActive = false;
  beepRemain    = 0;
  digitalWrite(PIN_BUZZER, LOW);
}

void tickBeep() {
  if (beepJamActive || beepRemain <= 0 || millis() < beepNextMs) return;
  beepState = !beepState;
  digitalWrite(PIN_BUZZER, beepState ? HIGH : LOW);
  beepNextMs = millis() + (beepState ? T_BEEP_ON : T_BEEP_OFF);
  if (--beepRemain <= 0) digitalWrite(PIN_BUZZER, LOW);
}

// --- Gui Google Sheets ---
struct SheetData {
  char uid[12];
  uint32_t min;
  uint32_t fee;
  bool isEntry;
};

void taskSendSheet(void* pvParameters) {
  SheetData* data = (SheetData*)pvParameters;
  if (WiFi.status() == WL_CONNECTED) {
    WiFiClientSecure client;
    client.setInsecure();
    HTTPClient http;
    String url = String(GAS_URL)
      + "?uid=" + String(data->uid)
      + "&min=" + data->min
      + "&fee=" + data->fee
      + (data->isEntry ? "&type=IN" : "&type=OUT")
      + "&ts="  + String(millis() / 1000UL);
    if (http.begin(client, url)) {
      http.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);
      http.GET();
      http.end();
    }
  }
  free(data);
  vTaskDelete(NULL);
}

void sendToGoogleSheet(const char* uid, uint32_t min, uint32_t fee, bool isEntry) {
  SheetData* d = (SheetData*)malloc(sizeof(SheetData));
  if (!d) return;
  strlcpy(d->uid, uid, sizeof(d->uid));
  d->min     = min;
  d->fee     = fee;
  d->isEntry = isEntry;
  if (xTaskCreatePinnedToCore(taskSendSheet, "TaskGAS", 8192, d, 1, NULL, 1) != pdPASS) free(d);
}

// --- Luu tru Flash ---
void saveRecordsToNVS() {
  prefs.begin("parking", false);
  prefs.putBytes("records", parkRecords, sizeof(parkRecords));
  prefs.end();
}

void loadRecordsFromNVS() {
  prefs.begin("parking", true);
  size_t len = prefs.getBytesLength("records");
  if (len == sizeof(parkRecords)) {
    prefs.getBytes("records", parkRecords, sizeof(parkRecords));
    occupiedSW = 0;
    for (int i = 0; i < MAX_RECORDS; i++) {
      if (parkRecords[i].active) occupiedSW++;
    }
  } else {
    memset(parkRecords, 0, sizeof(parkRecords));
    occupiedSW = 0;
  }
  prefs.end();
}