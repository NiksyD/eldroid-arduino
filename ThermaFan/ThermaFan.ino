#include <WiFi.h>
#include <FirebaseESP32.h>

// Load sensitive credentials
#include "secrets.h"

// Firebase objects
FirebaseData fbdo;
FirebaseAuth auth;
FirebaseConfig config;

// Hardware Pins
#define LED_PIN 2 // Safe output pin (GPIO 2 - connects to external LED & built-in LED)

// Non-blocking timer tracking
unsigned long lastFirebaseUpdate = 0;
const unsigned long FIREBASE_INTERVAL_MS = 1000; // 1-second interval for real-time responsiveness

// LED state tracking
String currentCommand = "OFF";
String actualLedState = "OFF";

void onWiFiEvent(WiFiEvent_t event) {
  switch (event) {
    case ARDUINO_EVENT_WIFI_STA_GOT_IP:
      Serial.println();
      Serial.println("[Wi-Fi] Status: Connected!");
      Serial.printf("[Wi-Fi] Connected to: %s\n", WiFi.SSID().c_str());
      Serial.printf("[Wi-Fi] IP Address:   %s\n", WiFi.localIP().toString().c_str());
      Serial.printf("[Wi-Fi] Signal (RSSI): %d dBm\n", WiFi.RSSI());
      Serial.println("------------------------------------------");
      break;
    case ARDUINO_EVENT_WIFI_STA_DISCONNECTED:
      Serial.println("[Wi-Fi] Disconnected. Reconnecting...");
      break;
    default:
      break;
  }
}

void initWiFi() {
  Serial.println();
  Serial.println("==========================================");
  Serial.println("   ThermaFan ESP32 System Initializing    ");
  Serial.println("==========================================");

  WiFi.onEvent(onWiFiEvent);
  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  Serial.printf("Connecting to Wi-Fi: %s", WIFI_SSID);

  unsigned long startAttemptTime = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - startAttemptTime < 15000) {
    delay(500);
    Serial.print(".");
  }

  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("\n[Wi-Fi] Connecting in background...");
  }
}

void syncTime() {
  // SSL needs accurate time for certificate validation
  configTime(8 * 3600, 0, "pool.ntp.org", "time.nist.gov");
  Serial.print("[NTP] Syncing clock");
  time_t now = time(nullptr);
  unsigned long startAttempt = millis();
  while (now < 1000000 && millis() - startAttempt < 10000) {
    delay(300);
    Serial.print(".");
    now = time(nullptr);
  }
  Serial.println();
  if (now > 1000000) {
    struct tm timeinfo;
    localtime_r(&now, &timeinfo);
    Serial.printf("[NTP] Time synced: %s", asctime(&timeinfo));
  } else {
    Serial.println("[NTP] Time sync pending, continuing...");
  }
}

void initFirebase() {
  // Set Firebase host and legacy token / secret
  config.database_url = FIREBASE_HOST;
  config.host = FIREBASE_HOST;
  config.signer.tokens.legacy_token = FIREBASE_AUTH;

  // SSL Buffer configurations
  fbdo.setBSSLBufferSize(4096, 1024);
  fbdo.setResponseSize(2048);

  // Auto-reconnect handling
  config.timeout.wifiReconnect = 10 * 1000;
  Firebase.reconnectNetwork(true);

  // Initialize Firebase client
  Firebase.begin(&config, &auth);
  Firebase.setReadTimeout(fbdo, 1000 * 60);
  Firebase.setwriteSizeLimit(fbdo, "tiny");

  Serial.println("Firebase initialized.");
}

void setup() {
  Serial.begin(115200);
  delay(1000); // Startup settle delay

  // Initialize LED GPIO pin
  pinMode(LED_PIN, OUTPUT);
  digitalWrite(LED_PIN, LOW); // Default to OFF

  initWiFi();
  syncTime();
  initFirebase();

  Serial.println("==========================================");
  Serial.println("   System Ready: Listening for LED Commands");
  Serial.println("==========================================");
}

void handleFirebaseTasks() {
  if (!Firebase.ready()) return;

  if (millis() - lastFirebaseUpdate >= FIREBASE_INTERVAL_MS || lastFirebaseUpdate == 0) {
    lastFirebaseUpdate = millis();

    // 1. Retrieve the LED command from Firebase
    if (Firebase.getString(fbdo, "/led_control/command")) {
      String cmd = fbdo.stringData();
      cmd.trim();
      cmd.toUpperCase();

      // Check if command is valid
      if (cmd == "ON") {
        if (actualLedState != "ON") {
          digitalWrite(LED_PIN, HIGH);
          actualLedState = "ON";
          Serial.println("[LED] State Changed -> ON (GPIO 2 HIGH)");
        }
      } else if (cmd == "OFF") {
        if (actualLedState != "OFF") {
          digitalWrite(LED_PIN, LOW);
          actualLedState = "OFF";
          Serial.println("[LED] State Changed -> OFF (GPIO 2 LOW)");
        }
      } else {
        // Safe handling of invalid command (avoids crash per requirement 8)
        Serial.printf("[LED] Warning: Unknown command received: '%s'\n", cmd.c_str());
      }
      currentCommand = cmd;
    } else {
      Serial.printf("[Firebase] Read command failed: %s\n", fbdo.errorReason().c_str());
    }

    // 2. Report actual LED state back to Firebase
    if (!Firebase.setString(fbdo, "/led_control/status", actualLedState)) {
      Serial.printf("[Firebase] Send status failed: %s\n", fbdo.errorReason().c_str());
    }

    // 3. Report heartbeat/online status and timestamp
    Firebase.setBool(fbdo, "/led_control/online", true);
    Firebase.setInt(fbdo, "/led_control/last_seen", (int)time(nullptr));

    Serial.printf("[Heartbeat] CMD: %s | LED: %s | Online: true | RSSI: %d dBm\n",
                  currentCommand.c_str(), actualLedState.c_str(), WiFi.RSSI());
  }
}

void loop() {
  // 1. Maintain Firebase non-blocking read/write operations
  handleFirebaseTasks();

  // 2. Add your fan control and sensor readings here (runs smooth and unblocked)
}
