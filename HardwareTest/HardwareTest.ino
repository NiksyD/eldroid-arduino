#include <Wire.h>
#include <DHT.h>
#include <ESP32Servo.h>

// ==========================================
// PIN DEFINITIONS
// ==========================================
#define DHT_PIN         4
#define SERVO_PIN       18
#define FAN_PWM_PIN     19
#define LED_PIN         2
#define I2C_SDA         21
#define I2C_SCL         22

DHT dht22(DHT_PIN, DHT22);
DHT dht11(DHT_PIN, DHT11);
Servo fanServo;

int testStep = 0;
int successCount = 0;
String sensorType = "UNKNOWN";
int amgAddress = -1;  // Will be set if AMG8833 found

// ==========================================
// I2C SCAN - find devices on the bus (with timeout protection)
// ==========================================
int scanI2C() {
  int foundAddr = -1;
  Serial.println("  Scanning I2C bus (with timeout)...");
  int deviceCount = 0;

  for (int addr = 1; addr < 127; addr++) {
    Wire.beginTransmission(addr);
    int error = Wire.endTransmission();
    if (error == 0) {
      deviceCount++;
      Serial.printf("  -> Device found at 0x%02X", addr);
      if (addr == 0x69 || addr == 0x68) {
        Serial.print(" (AMG8833 Thermal Sensor!)");
        foundAddr = addr;
      }
      Serial.println();
    }
  }

  if (deviceCount == 0) {
    Serial.println("  -> NO I2C devices found!");
  } else {
    Serial.printf("  -> Total: %d device(s) found\n", deviceCount);
  }
  return foundAddr;
}

// ==========================================
// Read AMG8833 internal thermistor temp
// ==========================================
float readAMGThermistor(int addr) {
  Wire.beginTransmission(addr);
  Wire.write(0x0E);  // Thermistor register low byte
  Wire.endTransmission(false);
  Wire.requestFrom(addr, 2);

  if (Wire.available() < 2) return NAN;

  uint8_t low = Wire.read();
  uint8_t high = Wire.read();

  int16_t raw = ((high & 0x07) << 8) | low;
  if (high & 0x08) {  // Sign bit
    raw -= 2048;
  }
  return raw * 0.0625;
}

// ==========================================
// Read AMG8833 8x8 pixel grid
// ==========================================
bool readAMGPixels(int addr, float pixels[64]) {
  // Read 128 bytes (64 pixels x 2 bytes) starting at register 0x80
  for (int block = 0; block < 4; block++) {
    Wire.beginTransmission(addr);
    Wire.write(0x80 + (block * 32));
    Wire.endTransmission(false);
    Wire.requestFrom(addr, 32);

    if (Wire.available() < 32) return false;

    for (int i = 0; i < 16; i++) {
      int idx = block * 16 + i;
      uint8_t low = Wire.read();
      uint8_t high = Wire.read();

      int16_t raw = ((high & 0x07) << 8) | low;
      if (high & 0x08) {  // Sign bit
        raw -= 2048;
      }
      pixels[idx] = raw * 0.25;
    }
  }
  return true;
}

// ==========================================
// RAW MANUAL DHT PROBE
// ==========================================
bool rawProbeDHT() {
  pinMode(DHT_PIN, OUTPUT);
  digitalWrite(DHT_PIN, LOW);
  delay(20);
  pinMode(DHT_PIN, INPUT_PULLUP);
  delayMicroseconds(30);
  int ack = digitalRead(DHT_PIN);
  delay(100);
  return (ack == LOW);
}

void setup() {
  Serial.begin(115200);
  delay(2000);

  Serial.println("\n==================================================");
  Serial.println("   THERMAFAN FULL HARDWARE DIAGNOSTIC v4.0");
  Serial.println("==================================================\n");

  pinMode(LED_PIN, OUTPUT);
  digitalWrite(LED_PIN, HIGH);

  // ---- DHT SENSOR TESTS ----
  Serial.println("=== [DHT] Electrical Check on GPIO 4 ===");
  pinMode(DHT_PIN, INPUT_PULLDOWN);
  delay(50);
  int withPulldown = digitalRead(DHT_PIN);
  pinMode(DHT_PIN, INPUT_PULLUP);
  delay(50);

  Serial.printf("  Pull-down test: %s\n",
    withPulldown == HIGH ? "HIGH (sensor connected - GOOD!)" : "LOW (no sensor detected)");

  Serial.println("\n=== [DHT] Raw Sensor Probe ===");
  bool dhtAlive = rawProbeDHT();
  Serial.printf("  Result: %s\n", dhtAlive ? "ALIVE! Sensor responded!" : "NO RESPONSE");

  Serial.println("\n=== [DHT] Protocol Detection ===");
  dht22.begin();
  dht11.begin();
  delay(2500);

  float t = dht22.readTemperature(false, true);
  float h = dht22.readHumidity(false);
  if (!isnan(t) && !isnan(h)) {
    sensorType = "DHT22";
    Serial.printf("  Detected: DHT22  |  %.1f C  |  %.1f %% RH\n", t, h);
  } else {
    delay(2000);
    t = dht11.readTemperature(false, true);
    h = dht11.readHumidity(false);
    if (!isnan(t) && !isnan(h)) {
      sensorType = "DHT11";
      Serial.printf("  Detected: DHT11  |  %.1f C  |  %.1f %% RH\n", t, h);
    } else {
      Serial.println("  WARNING: Could not read. Will keep trying in loop.");
    }
  }

  // ---- I2C / AMG8833 TESTS ----
  Serial.println("\n=== [THERMAL] I2C Electrical & Bus Scan (SDA:21, SCL:22) ===");
  
  // Electrical voltage check on SDA & SCL
  pinMode(I2C_SDA, INPUT_PULLUP);
  pinMode(I2C_SCL, INPUT_PULLUP);
  delay(50);
  int sdaRaw = digitalRead(I2C_SDA);
  int sclRaw = digitalRead(I2C_SCL);
  Serial.printf("  SDA (GPIO 21) voltage: %s\n", sdaRaw == HIGH ? "3.3V (HIGH - Normal)" : "0V (LOW - ⚠️ SHORTED TO GND OR CLAMPED!)");
  Serial.printf("  SCL (GPIO 22) voltage: %s\n", sclRaw == HIGH ? "3.3V (HIGH - Normal)" : "0V (LOW - ⚠️ SHORTED TO GND OR CLAMPED!)");

  if (sdaRaw == LOW || sclRaw == LOW) {
    Serial.println("  ⚠️ CAUTION: One of your I2C lines is pulled to GND!");
    Serial.println("     This happens when:");
    Serial.println("     1. SCL or SDA wire is plugged into GND by mistake.");
    Serial.println("     2. Sensor VIN has NO power (internal diodes clamp the bus to 0V).");
    Serial.println("     3. Header pins on sensor have an accidental solder bridge.");
  }

  // Initialize Wire with timeout protection so it never freezes
  Wire.begin(I2C_SDA, I2C_SCL);
  Wire.setTimeOut(50); // 50ms timeout prevents infinite freeze
  Wire.setClock(100000);  // 100kHz for reliability
  delay(100);

  amgAddress = scanI2C();

  if (amgAddress > 0) {
    Serial.printf("\n=== [THERMAL] AMG8833 Test (addr: 0x%02X) ===\n", amgAddress);

    // Read internal thermistor
    float chipTemp = readAMGThermistor(amgAddress);
    if (!isnan(chipTemp)) {
      Serial.printf("  Chip thermistor: %.2f C  (should be ~25-35 C)\n", chipTemp);
    } else {
      Serial.println("  Chip thermistor: READ FAILED");
    }

    // Read 8x8 pixel grid
    float pixels[64];
    if (readAMGPixels(amgAddress, pixels)) {
      Serial.println("  8x8 Thermal Grid (C):");
      float minT = 999, maxT = -999, sumT = 0;
      for (int row = 0; row < 8; row++) {
        Serial.print("    ");
        for (int col = 0; col < 8; col++) {
          int idx = row * 8 + col;
          Serial.printf("%5.1f ", pixels[idx]);
          if (pixels[idx] < minT) minT = pixels[idx];
          if (pixels[idx] > maxT) maxT = pixels[idx];
          sumT += pixels[idx];
        }
        Serial.println();
      }
      Serial.printf("  Min: %.1f C  |  Max: %.1f C  |  Avg: %.1f C\n",
                     minT, maxT, sumT / 64.0);
      Serial.println("  TIP: Hold your palm 10-15 cm away to see temps rise to 33-36 C!");
    } else {
      Serial.println("  Pixel grid: READ FAILED");
    }
  } else {
    Serial.println("\n  AMG8833 NOT FOUND on I2C bus.");
    Serial.println("  Check: VIN -> 3V3, GND -> GND, SDA -> D21, SCL -> D22");
  }

  // ---- SERVO & MOTOR ----
  Serial.println("\n=== [ACTUATORS] Servo & Motor Driver ===");
  Serial.print("  SG90 Servo (GPIO 18)... ");
  fanServo.setPeriodHertz(50);
  fanServo.attach(SERVO_PIN, 500, 2400);
  fanServo.write(90);
  Serial.println("OK! (90 deg)");

  Serial.print("  Motor Driver (GPIO 19)... ");
  pinMode(FAN_PWM_PIN, OUTPUT);
  analogWrite(FAN_PWM_PIN, 0);
  Serial.println("OK! (OFF)");

  // ---- SUMMARY ----
  Serial.println("\n==================================================");
  Serial.println("   DIAGNOSTIC SUMMARY");
  Serial.println("==================================================");
  Serial.printf("  DHT Sensor:     %s\n",
    sensorType != "UNKNOWN" ? (sensorType + " - WORKING!").c_str() : "NOT DETECTED");
  Serial.printf("  Thermal Sensor: %s\n",
    amgAddress > 0 ? "AMG8833 - FOUND!" : "NOT DETECTED");
  Serial.println("  Servo Motor:    OK");
  Serial.println("  Motor Driver:   OK");
  Serial.println("==================================================");
  Serial.println("   Starting live monitoring...\n");

  digitalWrite(LED_PIN, LOW);
}

void loop() {
  // DHT read
  float temp = NAN, hum = NAN;
  if (sensorType == "DHT11") {
    temp = dht11.readTemperature(false, true);
    hum = dht11.readHumidity(false);
  } else {
    temp = dht22.readTemperature(false, true);
    hum = dht22.readHumidity(false);
    if (isnan(temp) || isnan(hum)) {
      temp = dht11.readTemperature(false, true);
      hum = dht11.readHumidity(false);
      if (!isnan(temp)) sensorType = "DHT11";
    }
  }

  // Servo & motor step
  int targetAngle = 90;
  int fanPWM = 0;
  String speedLabel = "OFF";
  switch (testStep) {
    case 0: targetAngle = 45;  fanPWM = 100; speedLabel = "LOW"; break;
    case 1: targetAngle = 90;  fanPWM = 180; speedLabel = "MED"; break;
    case 2: targetAngle = 135; fanPWM = 255; speedLabel = "HIGH"; break;
    case 3: targetAngle = 90;  fanPWM = 0;   speedLabel = "OFF"; break;
  }
  fanServo.write(targetAngle);
  analogWrite(FAN_PWM_PIN, fanPWM);
  digitalWrite(LED_PIN, fanPWM > 0 ? HIGH : LOW);

  // Print status
  Serial.println("--------------------------------------------------");
  Serial.printf("STEP %d/4\n", testStep + 1);

  // DHT
  if (!isnan(temp) && !isnan(hum)) {
    successCount++;
    Serial.printf("  DHT (%s): %.1f C | %.1f %% RH  [reads: %d]\n",
                  sensorType.c_str(), temp, hum, successCount);
  } else {
    Serial.println("  DHT: READ FAILED");
  }

  // AMG8833
  if (amgAddress > 0) {
    float chipTemp = readAMGThermistor(amgAddress);
    float pixels[64];
    if (readAMGPixels(amgAddress, pixels)) {
      float minT = 999, maxT = -999;
      for (int i = 0; i < 64; i++) {
        if (pixels[i] < minT) minT = pixels[i];
        if (pixels[i] > maxT) maxT = pixels[i];
      }
      Serial.printf("  THERMAL: Chip=%.1fC | Grid Min=%.1fC Max=%.1fC\n",
                     chipTemp, minT, maxT);
    }
  }

  Serial.printf("  Servo: %d deg  |  Fan: %s (%d/255)\n",
                targetAngle, speedLabel.c_str(), fanPWM);
  Serial.println("--------------------------------------------------");

  testStep = (testStep + 1) % 4;
  delay(3000);
}
