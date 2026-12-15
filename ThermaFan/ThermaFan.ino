#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <Wire.h>
#include <DHT.h>
#include <ESP32Servo.h>
#include <FirebaseESP32.h>

// Load sensitive credentials (WIFI_SSID, WIFI_PASSWORD, FIREBASE_HOST, FIREBASE_AUTH)
#include "secrets.h"

// ==========================================
// 📌 PIN CONFIGURATION (Matches Hardware Team)
// ==========================================
#define SDA_PIN         21   // GPIO 21 - AMG8833 SDA
#define SCL_PIN         22   // GPIO 22 - AMG8833 SCL
#define DHT_PIN         4    // GPIO 4  - DHT22 Data
#define SERVO_PIN       18   // GPIO 18 - SG90 Servo Signal
#define ENA             25   // GPIO 25 - L298N ENA (PWM Speed)
#define IN1             26   // GPIO 26 - L298N IN1
#define IN2             27   // GPIO 27 - L298N IN2
#define LED_PIN         2    // GPIO 2  - ESP32 Onboard LED

#define FIREBASE_PROJECT_ID "eldroid-fd72d"
#define FAN_DOC_PATH        "fans/thermafan_01"
#define AMG8833_ADDR        0x69

// ==========================================
// ⚙️ TRACKING SETTINGS
// ==========================================
const int MIN_ANGLE = 35;
const int MAX_ANGLE = 145;
const float DETECTION_THRESHOLD = 2.0;
const unsigned long TARGET_TIMEOUT = 4000;
const unsigned long SENSOR_INTERVAL = 250;
const unsigned long DHT_INTERVAL = 2000;
const unsigned long FIRESTORE_INTERVAL = 2000;
const float DEAD_BAND = 0.8;
const float TRACKING_GAIN = 2.0;

// Hardware objects
DHT dht(DHT_PIN, DHT22);
Servo fanServo;

// Firebase objects
FirebaseData fbdo;
FirebaseAuth auth;
FirebaseConfig config;

// Timers
unsigned long lastSensorRead = 0;
unsigned long lastDHTRead = 0;
unsigned long lastFirestoreSync = 0;
unsigned long lastTargetTime = 0;

// Live telemetry & command state
float ambientTemp = 27.0;
float humidity = 65.0;
float thermalPixels[64];
bool amgConnected = false;
bool isPersonDetected = false;
float personAngle = 90.0;
int fanAngle = 90;
bool fanPower = true;
int fanSpeed = 2; // 0=OFF, 1=LOW, 2=MED, 3=HIGH
String currentMode = "auto"; // "auto" or "manual"
unsigned long lastCommandFetch = 0;
const unsigned long COMMAND_FETCH_INTERVAL = 2000;

// ==========================================
// 🌡️ AMG8833 I2C HELPER
// ==========================================
bool readAMGPixels(float pixels[64]) {
  for (int block = 0; block < 4; block++) {
    Wire.beginTransmission(AMG8833_ADDR);
    Wire.write(0x80 + (block * 32));
    if (Wire.endTransmission(false) != 0) return false;
    Wire.requestFrom(AMG8833_ADDR, 32);
    if (Wire.available() < 32) return false;

    for (int i = 0; i < 16; i++) {
      int idx = block * 16 + i;
      uint8_t low = Wire.read();
      uint8_t high = Wire.read();
      int16_t raw = ((high & 0x07) << 8) | low;
      if (high & 0x08) raw -= 2048;
      pixels[idx] = raw * 0.25;
    }
  }
  return true;
}

void setFan(bool state, int speedLevel) {
  fanPower = state;
  fanSpeed = state ? speedLevel : 0;

  if (state && speedLevel > 0) {
    digitalWrite(IN1, HIGH);
    digitalWrite(IN2, LOW);
    int pwm = 160;
    if (speedLevel == 1) pwm = 100;
    else if (speedLevel == 2) pwm = 175;
    else if (speedLevel >= 3) pwm = 255;
    analogWrite(ENA, pwm);
    digitalWrite(LED_PIN, HIGH);
  } else {
    analogWrite(ENA, 0);
    digitalWrite(IN1, LOW);
    digitalWrite(IN2, LOW);
    digitalWrite(LED_PIN, LOW);
  }
}

void setServo(int angle) {
  fanAngle = constrain(angle, MIN_ANGLE, MAX_ANGLE);
  fanServo.write(fanAngle);
}

void onWiFiEvent(WiFiEvent_t event) {
  switch (event) {
    case ARDUINO_EVENT_WIFI_STA_GOT_IP:
      Serial.println("\n[Wi-Fi] Connected! IP: " + WiFi.localIP().toString());
      break;
    case ARDUINO_EVENT_WIFI_STA_DISCONNECTED:
      Serial.println("[Wi-Fi] Disconnected. Reconnecting...");
      break;
    default:
      break;
  }
}

void initWiFi() {
  WiFi.onEvent(onWiFiEvent);
  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  Serial.printf("Connecting to Wi-Fi: %s", WIFI_SSID);
  unsigned long start = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - start < 15000) {
    delay(500);
    Serial.print(".");
  }
  Serial.println();
}

void initFirebase() {
  config.database_url = FIREBASE_HOST;
  config.host = FIREBASE_HOST;
  config.signer.tokens.legacy_token = FIREBASE_AUTH;
  fbdo.setBSSLBufferSize(4096, 1024);
  fbdo.setResponseSize(2048);
  config.timeout.wifiReconnect = 10000;
  Firebase.reconnectNetwork(true);
  Firebase.begin(&config, &auth);
  Serial.println("[Firebase] Initialized.");
}

void readDHT() {
  if (millis() - lastDHTRead < DHT_INTERVAL) return;
  lastDHTRead = millis();

  float t = dht.readTemperature();
  float h = dht.readHumidity();
  if (!isnan(t)) ambientTemp = t;
  if (!isnan(h)) humidity = h;
}

void readThermalSensor() {
  if (millis() - lastSensorRead < SENSOR_INTERVAL) return;
  lastSensorRead = millis();

  if (!readAMGPixels(thermalPixels)) {
    amgConnected = false;
    return;
  }
  amgConnected = true;

  float total = 0;
  for (int i = 0; i < 64; i++) total += thermalPixels[i];
  float averageTemp = total / 64.0;

  float weightedX = 0;
  float totalWeight = 0;
  float highestTemp = -100;

  for (int y = 0; y < 8; y++) {
    for (int x = 0; x < 8; x++) {
      float temp = thermalPixels[y * 8 + x];
      if (temp > highestTemp) highestTemp = temp;

      float difference = temp - averageTemp;
      if (difference > DETECTION_THRESHOLD) {
        weightedX += x * difference;
        totalWeight += difference;
      }
    }
  }

  if (totalWeight > 0 && highestTemp > 27.0) {
    float centerX = weightedX / totalWeight;
    float targetOffset = centerX - 3.5;
    personAngle = (centerX / 7.0) * 180.0;
    isPersonDetected = true;
    lastTargetTime = millis();

    if (currentMode == "auto") {
      if (abs(targetOffset) > DEAD_BAND) {
        int adjustment = round(targetOffset * TRACKING_GAIN);
        setServo(fanAngle + adjustment);
      }

      if (fanPower) {
        int thermalSpeed = 1;
        if (highestTemp > 33.5) thermalSpeed = 3;
        else if (highestTemp > 31.5) thermalSpeed = 2;

        // Also scale speed based on DHT22 ambient room temperature
        int roomSpeed = 1;
        if (ambientTemp >= 32.0) roomSpeed = 3;       // Hot room -> HIGH
        else if (ambientTemp >= 29.0) roomSpeed = 2;  // Warm room -> MED

        int speed = max(thermalSpeed, roomSpeed);
        setFan(true, speed);
      } else {
        setFan(false, 0);
      }
    }
  } else if (millis() - lastTargetTime > TARGET_TIMEOUT) {
    isPersonDetected = false;
    if (currentMode == "auto") {
      setFan(false, 0);
    }
  }
}

void fetchCommandsFromFirestore() {
  if (WiFi.status() != WL_CONNECTED) return;
  if (millis() - lastCommandFetch < COMMAND_FETCH_INTERVAL) return;
  lastCommandFetch = millis();

  String url = "https://firestore.googleapis.com/v1/projects/" + String(FIREBASE_PROJECT_ID) +
               "/databases/(default)/documents/" + String(FAN_DOC_PATH);

  WiFiClientSecure client;
  client.setInsecure();
  HTTPClient http;
  if (http.begin(client, url)) {
    int httpCode = http.GET();
    if (httpCode == 200) {
      String payload = http.getString();
      FirebaseJson doc;
      doc.setJsonData(payload);
      FirebaseJsonData data;

      if (doc.get(data, "fields/mode/stringValue")) {
        currentMode = data.stringValue;
      }
      if (doc.get(data, "fields/fanPower/booleanValue")) {
        fanPower = data.boolValue;
      }
      if (currentMode == "manual") {
        if (doc.get(data, "fields/fanSpeed/integerValue")) {
          fanSpeed = data.intValue;
        }
        if (doc.get(data, "fields/fanAngle/doubleValue")) {
          setServo((int)data.doubleValue);
        } else if (doc.get(data, "fields/fanAngle/integerValue")) {
          setServo(data.intValue);
        }
        setFan(fanPower, fanSpeed);
      } else if (!fanPower) {
        setFan(false, 0);
      }
    }
    http.end();
  }
}

void syncToFirestore() {
  if (WiFi.status() != WL_CONNECTED) return;
  if (millis() - lastFirestoreSync < FIRESTORE_INTERVAL) return;
  lastFirestoreSync = millis();

  FirebaseJson content;
  content.set("fields/ambientTemperature/doubleValue", ambientTemp);
  content.set("fields/isPersonDetected/booleanValue", isPersonDetected);
  content.set("fields/personAngle/doubleValue", personAngle);
  content.set("fields/fanPower/booleanValue", fanPower);
  content.set("fields/fanSpeed/integerValue", String(fanSpeed));
  content.set("fields/fanAngle/doubleValue", (double)fanAngle);
  content.set("fields/isOnline/booleanValue", true);

  if (amgConnected) {
    FirebaseJsonArray arr;
    for (int i = 0; i < 64; i++) {
      FirebaseJson val;
      val.set("doubleValue", thermalPixels[i]);
      arr.add(val);
    }
    content.set("fields/thermalMatrix/arrayValue/values", arr);
  }

  String url = "https://firestore.googleapis.com/v1/projects/" + String(FIREBASE_PROJECT_ID) +
               "/databases/(default)/documents/" + String(FAN_DOC_PATH) +
               "?updateMask.fieldPaths=ambientTemperature"
               "&updateMask.fieldPaths=isPersonDetected"
               "&updateMask.fieldPaths=personAngle"
               "&updateMask.fieldPaths=fanPower"
               "&updateMask.fieldPaths=fanSpeed"
               "&updateMask.fieldPaths=fanAngle"
               "&updateMask.fieldPaths=isOnline";
  if (amgConnected) {
    url += "&updateMask.fieldPaths=thermalMatrix";
  }

  WiFiClientSecure client;
  client.setInsecure();
  HTTPClient http;
  if (http.begin(client, url)) {
    http.addHeader("Content-Type", "application/json");
    int httpCode = http.PATCH(content.raw());
    if (httpCode > 0 && httpCode < 300) {
      Serial.printf("[Firestore] Synced! Temp: %.1fC | Target: %s (%.0f°) | Fan: %d\n",
                    ambientTemp, isPersonDetected ? "YES" : "NO", personAngle, fanSpeed);
    } else {
      Serial.printf("[Firestore] Sync error (%d): %s\n", httpCode, http.getString().c_str());
    }
    http.end();
  }
}

void setup() {
  Serial.begin(115200);
  delay(1000);

  pinMode(LED_PIN, OUTPUT);
  pinMode(ENA, OUTPUT);
  pinMode(IN1, OUTPUT);
  pinMode(IN2, OUTPUT);
  setFan(false, 0);

  dht.begin();
  Wire.begin(SDA_PIN, SCL_PIN);
  Wire.setTimeOut(50);
  Wire.setClock(100000);

  fanServo.setPeriodHertz(50);
  fanServo.attach(SERVO_PIN, 500, 2400);
  setServo(90);

  initWiFi();
  initFirebase();
}

void loop() {
  fetchCommandsFromFirestore();
  readDHT();
  readThermalSensor();
  syncToFirestore();
}
