
# 🛠️ ThermaFan Hardware Assembly & Wiring Guide

> **System Overview:** Automated temperature-responsive and directional fan system using the ESP32 microcontroller, AMG8833 8x8 infrared thermal array sensor, DHT22 ambient temperature sensor, SG90 servo motor, and DC motor driver module on a compact breadboard.

---

## ⚡ The 2 Golden Rules Before You Start

> [!WARNING]
> **1. Never power the SG90 Servo or Motor Driver from the ESP32's `3V3` pin**  
> Motors and servos draw sudden surge currents (up to 500mA) that cause the ESP32's onboard 3.3V voltage regulator to drop, triggering repeated brownout resets. The Servo and Motor Driver must be powered from the **5V rail (`VIN` from USB or an external 5V power supply)**.

> [!IMPORTANT]
> **2. Common Ground (`GND`) is Mandatory**  
> All components (ESP32, AMG8833, DHT22, Servo, Motor Driver, and Power Supply) must connect to the same **negative (`-`) rail** on the breadboard so all control signals share the exact same reference voltage.

---

## 🛠️ Step 1: Mechanical Assembly (Servo & Fan Mount)

1. **Find the 90° Center of the Servo:**
   - Gently rotate the white plastic gear horn on the SG90 servo with your fingers until it reaches its mechanical stop in one direction.
   - Rotate it back halfway between the two limits (approximately 90 degrees).
2. **Mount the Servo Body:**
   - Slide the SG90 body into the rectangular cutout of your servo mounting bracket.
   - Secure it from the sides using the two long pointed screws included in the servo bag.
3. **Mount the Horn and Fan Bracket:**
   - Push the servo arm (horn) onto the splined gear pointing **straight forward**.
   - Secure the arm with the tiny screw in the center of the gear.
   - Fasten the fan bracket to the arm using the small nuts and bolts.

---

## 🔌 Step 2: Set Up the Breadboard & Power Rails

Using a standard 300/330-point (half-size) breadboard:

1. Place the breadboard flat in front of you with the power rails along the edges.
2. Designate:
   - **`(+)` Red Rail:** **5V System Power**
   - **`(-)` Blue Rail:** **Common Ground (`GND`)**

> [!TIP]
> **Best Layout Practice (The Wide ESP32 Trick):**  
> If your ESP32 is too wide and blocks breadboard holes on one side, keep the ESP32 resting flat on your desk right beside the breadboard. Use **Female-to-Male jumper wires** to connect the ESP32 pins to the breadboard. This keeps your breadboard completely open and clutter-free!

---

## ⚡ Step 3: Wire the ESP32 Power Connections

1. Connect a jumper wire from the ESP32 **`GND`** pin → breadboard **Negative Rail (`-`)**.
2. Connect a jumper wire from the ESP32 **`VIN`** (or `5V`) pin → breadboard **Positive Rail (`+`)**.  
   *(When the ESP32 is plugged into USB, its `VIN` pin supplies 5V directly to this rail).*

---

## 🌡️ Step 4: Wire the DHT22 Ambient Temperature Sensor

Insert the 3 pins of your DHT22 module into 3 consecutive rows on the breadboard:

1. **`VCC` (`+`):** Connect to the ESP32 **`3V3`** pin (or to the 5V rail).
2. **`GND` (`-`):** Connect to the breadboard **Negative Rail (`-`)**.
3. **`DATA` (`OUT` / `S`):** Connect to **`GPIO 4`** (`D4`) on the ESP32.

---

## 🔄 Step 5: Wire the SG90 Servo Motor

Plug 3 Male-to-Male jumper wires into the female socket of the servo's cable:

1. **Brown / Black wire (`GND`):** Connect to the breadboard **Negative Rail (`-`)**.
2. **Red wire (`Power`):** Connect to the breadboard **Positive Rail (`+` 5V)**.
3. **Orange / Yellow wire (`Signal`):** Connect to **`GPIO 18`** (`D18`) on the ESP32.

---

## 💨 Step 6: Wire the DC Motor Driver Module

Because the fan only needs to blow air forward, we wire one direction pin to our speed control (PWM) and ground the other:

1. **Power (On the 3-port Blue Screw Block):**
   - **`12V` / `VCC`:** Connect to the breadboard **Positive Rail (`+` 5V)**.
   - **`GND`:** Connect to the breadboard **Negative Rail (`-`)**.
   - *(Keep the black plastic jumper cap firmly attached to the **`ENA`** pins).*
2. **Speed & Direction Control (Logic Header Pins):**
   - **`IN1` (or `INA` / `A-1A`):** Connect to **`GPIO 19`** (`D19`) on the ESP32 *(Controls fan speed via PWM)*.
   - **`IN2` (or `INB` / `A-1B`):** Connect to the breadboard **Negative Rail (`-`)** *(Keeps forward rotation locked)*.
3. **Motor Output Terminal (For the Fan):**
   - Connect the **Red wire (+)** and **Black wire (-)** of the DC fan into the **`OUT1` and `OUT2`** screw terminals.

---

## 👁️ Step 7: Wire the AMG8833 Infrared Thermal Array Sensor

The **AMG8833** is an 8x8 (64-pixel) infrared thermal sensor that tracks human heat signatures and position. It communicates with the ESP32 using the **I2C communication bus**.

### 1. Pin Wiring Connections
Insert the AMG8833 breakout board into free rows on your breadboard (or connect via female-to-male jumper wires):

* **`VIN` (or `VCC`):** Connect to the ESP32 **`3V3`** pin.  
  *(The AMG8833 is natively a 3.3V logic device; powering it from `3V3` protects the I2C lines).*
* **`GND`:** Connect to the breadboard **Negative Rail (`-`)**.
* **`SDA` (Serial Data):** Connect to **`GPIO 21`** (`D21`) on the ESP32.
* **`SCL` (Serial Clock):** Connect to **`GPIO 22`** (`D22`) on the ESP32.
* **`INT` (Interrupt):** Leave disconnected (not required for standard polling).
* **`AD0` (Address Select):** Leave disconnected (defaults the sensor's I2C address to **`0x69`**).

### 2. Mounting and Alignment
* Mount the AMG8833 facing **forward** in the same direction as the fan blades (either on the base aimed at the user, or directly on the panning fan bracket).
* This allows the 8x8 thermal grid (60° horizontal field of view) to detect whether a warm body is on the left, center, or right, enabling the SG90 servo to aim the fan directly at the detected person.

---

## 📊 Complete Master Wiring Summary Table

| Component | Pin / Wire | Connects To | Wire Function |
| :--- | :--- | :--- | :--- |
| **ESP32** | `VIN` | Breadboard `(+)` Rail | Supplies 5V to power rail |
| **ESP32** | `GND` | Breadboard `(-)` Rail | Common Ground reference |
| **DHT22** | `VCC` (`+`) | ESP32 `3V3` pin | Sensor 3.3V Power |
| **DHT22** | `GND` (`-`) | Breadboard `(-)` Rail | Sensor Ground |
| **DHT22** | `DATA` (`OUT`) | **`GPIO 4` (`D4`)** | Ambient Temperature Data |
| **SG90 Servo** | Red Wire | Breadboard `(+)` Rail | Servo 5V Power |
| **SG90 Servo** | Brown/Black Wire | Breadboard `(-)` Rail | Servo Ground |
| **SG90 Servo** | Orange/Yellow Wire | **`GPIO 18` (`D18`)** | Servo Angle Control (PWM) |
| **Motor Driver** | `12V` / `VCC` | Breadboard `(+)` Rail | Motor Power (5V) |
| **Motor Driver** | `GND` | Breadboard `(-)` Rail | Motor Ground |
| **Motor Driver** | `IN1` (or `A-1A`) | **`GPIO 19` (`D19`)** | Fan Speed Control (PWM) |
| **Motor Driver** | `IN2` (or `A-1B`) | Breadboard `(-)` Rail | Direction Pin tied to Ground |
| **AMG8833 Thermal** | `VIN` / `VCC` | ESP32 `3V3` pin | Thermal Sensor 3.3V Power |
| **AMG8833 Thermal** | `GND` | Breadboard `(-)` Rail | Sensor Ground |
| **AMG8833 Thermal** | `SDA` | **`GPIO 21` (`D21`)** | I2C Serial Data |
| **AMG8833 Thermal** | `SCL` | **`GPIO 22` (`D22`)** | I2C Serial Clock |

---

## 🧪 Step 8: How to Test the Complete Assembly

Once all connections are plugged in, upload a hardware diagnostic sketch to verify each subsystem:

1. **I2C & Thermal Sensor Test:** Run an I2C scanner sketch to confirm device detection at address **`0x69`**, then print the 8x8 temperature grid to the Serial Monitor.
2. **DHT22 Test:** Read and print live room temperature and humidity to ensure the ambient baseline is accurate.
3. **Servo Panning Test:** Sweep the SG90 servo smoothly between 45°, 90°, and 135° to confirm mechanical alignment without binding.
4. **Fan Speed Control Test:** Gradually ramp the PWM signal on `GPIO 19` (0 $\to$ 128 $\to$ 255) to confirm smooth speed transition on the DC fan.
