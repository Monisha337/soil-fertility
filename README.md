# 🌱 IoT-Based Soil Fertility Rate Degradation Monitoring System

An edge-computed IoT diagnostic prototype built using an **ESP32 microcontroller** to monitor soil health indicators in real time. Instead of relying on expensive industrial NPK probes, this system uses surrogate environmental indicators—Electrical Conductivity (via a TDS sensor), volumetric soil moisture, and root-zone temperature—to detect soil nutrient mining, fertilizer over-application, and moisture retention loss.

---

## 🛠️ Hardware Components

* **Microcontroller:** ESP32 NodeMCU DevKit V1 (ESP-WROOM-32)
* **Salinity / Conductivity Sensor:** Analog TDS Sensor Module V1.0 *(calibrated to measure Soil Solution EC)*
* **Moisture Sensor:** Capacitive Soil Moisture Sensor v1.2 *(corrosion-resistant)*
* **Temperature Sensor:** DS18B20 Waterproof Digital Temperature Probe *(1-Wire protocol)*
* **Local Display:** 0.96-inch I2C OLED Display (SSD1306)
* **Cloud & Mobile Interface:** Blynk IoT Platform

---

## ⚙️ How It Works

1. **Data Acquisition:** 
   * The **Capacitive Moisture Sensor** measures volumetric water content to track soil drying curves and water retention capacity.
   * The **Analog TDS Sensor** measures dissolved ion concentrations in a 1:5 soil-water slurry, which the firmware converts into Electrical Conductivity (EC in dS/m) to flag fertilizer overdosing or nutrient depletion.
   * The **DS18B20 Probe** captures root-zone temperature, allowing the ESP32 to run software-level temperature compensation equations so analog EC readings stay accurate despite heat fluctuations.
2. **Edge Processing:** The ESP32 processes the raw ADC and digital signals, compares them against crop-specific threshold matrices (calibrated for Paddy, Banana, and Groundnut), and determines the real-time soil status.
3. **Local & Cloud Output:** 
   * **OLED Display:** Prints live sensor values alongside immediate diagnostic alerts (e.g., `OPTIMAL`, `OVERDOSING`, `NUTRIENT MINING`) directly at the field site.
   * **Blynk IoT Integration:** Streams synchronized telemetry over Wi-Fi to the **Blynk mobile app and web dashboard**, allowing remote monitoring via virtual pins, real-time gauges, historical charts, and instant push notifications when soil parameters breach safe thresholds.

---

## 🔌 Pin Configuration

| Component | Pin | ESP32 GPIO | Protocol / Signal |
| :--- | :--- | :--- | :--- |
| **Analog TDS Sensor** | Signal (`A`) | `GPIO 36` (VP) | Analog Input (ADC1) |
| **Capacitive Moisture** | Signal (`AOUT`) | `GPIO 39` (VN) | Analog Input (ADC1) |
| **DS18B20 Temp Probe** | Data (`Yellow`) | `GPIO 4` | Digital 1-Wire *(with 4.7kΩ pull-up)* |
| **I2C OLED Display** | `SDA` / `SCL` | `GPIO 21` / `GPIO 22` | I2C Communication |

---

## 🚀 Setup & Deployment

1. Install the required libraries in Arduino IDE: `WiFi.h`, `BlynkSimpleEsp32.h`, `OneWire.h`, `DallasTemperature.h`, `Adafruit_GFX.h`, and `Adafruit_SSD1306.h`.
2. Create a new template in the **Blynk Console**, assign Virtual Pins (`V0` for Temperature, `V1` for Moisture, `V2` for EC/TDS, and `V3` for Status Alerts), and copy your `BLYNK_AUTH_TOKEN`.
3. Update the Wi-Fi credentials and Blynk Auth Token in the source code and flash it to the ESP32.
