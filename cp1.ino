/*
   ================================================================
       SOIL FERTILITY DEGRADATION MONITOR - FINAL VERSION
       ESP32 DevKit V1

       SENSORS
       ------------------------------------------------
       1. TDS module used as EC sensing front-end
       2. Capacitive soil moisture sensor
       3. DS18B20 REMOVED

       OUTPUTS
       ------------------------------------------------
       1. Red LED    -> Critical
       2. Green LED  -> Safe
       3. Yellow LED -> Warning
       4. Buzzer     -> Critical

       OLED
       ------------------------------------------------
       Crop
       EC
       Moisture
       Status

       BLYNK
       ------------------------------------------------
       V1 -> EC (dS/m)
       V2 -> Moisture (%)
       V4 -> Status (String)
       V5 -> Crop Selection

       V5:
       0 = Paddy
       1 = Banana
       2 = Groundnut

       BLYNK EVENTS
       ------------------------------------------------
       critical_alert -> Critical notification
       soil_warning   -> Warning notification
       daily_report   -> Hourly soil health report

       TEMPERATURE SENSOR
       ------------------------------------------------
       REMOVED COMPLETELY

       DEMO MODE
       ------------------------------------------------
       REMOVED COMPLETELY
   ================================================================
*/


// ================================================================
// BLYNK CONFIGURATION
// ================================================================

#define BLYNK_TEMPLATE_ID "TMPL34Fl0UBvt"
#define BLYNK_TEMPLATE_NAME "crop fertility monitor"
#define BLYNK_AUTH_TOKEN "77pyVOSvBrJgyIVi-z1Y4SsgPKCOa7OJ"


#include <WiFi.h>
#include <BlynkSimpleEsp32.h>

#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>


// ================================================================
// WIFI
// ================================================================

char ssid[] = "vivo Y28s 5G";
char pass[] = "gowthami123";


// ================================================================
// OLED
// ================================================================

#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64

#define OLED_RESET -1
#define OLED_ADDRESS 0x3C

Adafruit_SSD1306 display(
  SCREEN_WIDTH,
  SCREEN_HEIGHT,
  &Wire,
  OLED_RESET
);


// ================================================================
// PIN DEFINITIONS
// ================================================================

#define TDS_PIN       36
#define MOISTURE_PIN  39

#define LED_RED       14
#define LED_GREEN     12
#define LED_YELLOW    13

#define BUZZER_PIN    5


// ================================================================
// BLYNK TIMER
// ================================================================

BlynkTimer timer;


// ================================================================
// ADC CONFIGURATION
// ================================================================

const float ADC_MAX  = 4095.0;
const float ADC_VREF = 3.3;


// ================================================================
// EC CALIBRATION FACTOR
// ================================================================
//
// IMPORTANT:
// This value can later be calibrated using a known EC solution.
//
// For now:
//     EC_K_VALUE = 1.0
//
// ================================================================

const float EC_K_VALUE = 1.0;


// ================================================================
// MOISTURE CALIBRATION
// ================================================================
//
// Change these after testing your actual sensor.
//
// Lower raw value = wetter
//
// WET_RAW = wet condition
// DRY_RAW = dry condition
// ================================================================

const int WET_RAW = 1200;
const int DRY_RAW = 3000;


// ================================================================
// CROP DEFINITIONS
// ================================================================

enum Crop
{
  PADDY = 0,
  BANANA = 1,
  GROUNDNUT = 2
};

int selectedCrop = PADDY;


// ================================================================
// LIVE SENSOR VALUES
// ================================================================

float liveEC = 0.0;
float liveMoisture = 0.0;

String liveStatus = "STARTING";
String liveAlert = "NONE";


// ================================================================
// STATUS LEVELS
// ================================================================

#define STATUS_SAFE       0
#define STATUS_WARNING    1
#define STATUS_CRITICAL   2
#define STATUS_ERROR      3

int currentStatus = STATUS_SAFE;
int previousStatus = STATUS_SAFE;


// ================================================================
// HOURLY REPORT TIMER
// ================================================================

unsigned long lastReportTime = 0;

const unsigned long REPORT_INTERVAL =
  3600000UL;   // 1 hour


// ================================================================
// NOTIFICATION CONTROL
// ================================================================

bool firstSensorReading = true;


// ================================================================
// GET CROP NAME
// ================================================================

String getCropName()
{
  switch (selectedCrop)
  {
    case PADDY:
      return "PADDY";

    case BANANA:
      return "BANANA";

    case GROUNDNUT:
      return "GROUNDNUT";

    default:
      return "PADDY";
  }
}


// ================================================================
// READ EC
// ================================================================

float readEC()
{
  int raw = analogRead(TDS_PIN);

  float voltage =
    raw * (ADC_VREF / ADC_MAX);

  /*
     DS18B20 temperature compensation has been removed.

     Therefore the measured voltage is used directly.
  */

  float compensatedVoltage = voltage;


  /*
     Scale 3.3V ADC measurement
     toward the 5V reference used by
     the original regression curve.
  */

  float scaledVoltage =
    compensatedVoltage * (5.0 / 3.3);


  /*
     Polynomial EC estimation curve.

     IMPORTANT:
     This requires calibration with a known EC
     standard solution for accurate real-world values.
  */

  float ec_uS =
      (133.42 * scaledVoltage * scaledVoltage * scaledVoltage)
    - (255.86 * scaledVoltage * scaledVoltage)
    + (857.39 * scaledVoltage);


  if (ec_uS < 0)
  {
    ec_uS = 0;
  }


  /*
     Convert:

     1000 µS/cm = 1 dS/m
  */

  float ec_dSm =
    (ec_uS / 1000.0) * EC_K_VALUE;


  return ec_dSm;
}


// ================================================================
// READ MOISTURE
// ================================================================

float readMoisture()
{
  int raw = analogRead(MOISTURE_PIN);


  /*
     Convert raw ADC value to percentage.

     WET_RAW  -> approximately 100%
     DRY_RAW  -> approximately 0%
  */

  float moisture =
    100.0 *
    ((float)DRY_RAW - raw) /
    ((float)DRY_RAW - WET_RAW);


  /*
     Limit to 0-100%.
  */

  if (moisture < 0)
  {
    moisture = 0;
  }

  if (moisture > 100)
  {
    moisture = 100;
  }


  return moisture;
}


// ================================================================
// EVALUATE PADDY
// ================================================================

void evaluatePaddy()
{
  currentStatus = STATUS_SAFE;
  liveAlert = "NONE";


  /*
     CRITICAL:
     Moisture below 60%
  */

  if (liveMoisture < 60.0)
  {
    currentStatus = STATUS_CRITICAL;
    liveAlert = "LOW MOISTURE";
    return;
  }


  /*
     CRITICAL:
     EC above 1.8 dS/m
  */

  if (liveEC > 1.8)
  {
    currentStatus = STATUS_CRITICAL;
    liveAlert = "HIGH EC / SALINITY";
    return;
  }


  /*
     SAFE OPERATIONAL WINDOW:

     Moisture = 70-90%
     EC       = 0.5-0.9 dS/m
  */

  if (
      liveMoisture < 70.0 ||
      liveMoisture > 90.0 ||
      liveEC < 0.5 ||
      liveEC > 0.9
     )
  {
    currentStatus = STATUS_WARNING;
    liveAlert = "OUTSIDE OPTIMAL RANGE";
  }
}


// ================================================================
// EVALUATE BANANA
// ================================================================

void evaluateBanana()
{
  currentStatus = STATUS_SAFE;
  liveAlert = "NONE";


  /*
     CRITICAL:
     Moisture below 40%
  */

  if (liveMoisture < 40.0)
  {
    currentStatus = STATUS_CRITICAL;
    liveAlert = "LOW MOISTURE";
    return;
  }


  /*
     CRITICAL:
     EC below 0.3 dS/m
  */

  if (liveEC < 0.3)
  {
    currentStatus = STATUS_CRITICAL;
    liveAlert = "LOW EC / NUTRIENT MINING";
    return;
  }


  /*
     SAFE:

     Moisture = 50-70%
     EC       = 0.32-0.76 dS/m
  */

  if (
      liveMoisture < 50.0 ||
      liveMoisture > 70.0 ||
      liveEC < 0.32 ||
      liveEC > 0.76
     )
  {
    currentStatus = STATUS_WARNING;
    liveAlert = "OUTSIDE OPTIMAL RANGE";
  }
}


// ================================================================
// EVALUATE GROUNDNUT
// ================================================================

void evaluateGroundnut()
{
  currentStatus = STATUS_SAFE;
  liveAlert = "NONE";


  /*
     CRITICAL:
     Excess moisture above 60%
  */

  if (liveMoisture > 60.0)
  {
    currentStatus = STATUS_CRITICAL;
    liveAlert = "EXCESS MOISTURE";
    return;
  }


  /*
     CRITICAL:
     EC above 0.9 dS/m
  */

  if (liveEC > 0.9)
  {
    currentStatus = STATUS_CRITICAL;
    liveAlert = "HIGH EC / SALINITY";
    return;
  }


  /*
     SAFE:

     Moisture = 30-50%
     EC       = 0.15-0.38 dS/m
  */

  if (
      liveMoisture < 30.0 ||
      liveMoisture > 50.0 ||
      liveEC < 0.15 ||
      liveEC > 0.38
     )
  {
    currentStatus = STATUS_WARNING;
    liveAlert = "OUTSIDE OPTIMAL RANGE";
  }
}


// ================================================================
// EVALUATE SELECTED CROP
// ================================================================

void evaluateCrop()
{
  if (selectedCrop == PADDY)
  {
    evaluatePaddy();
  }

  else if (selectedCrop == BANANA)
  {
    evaluateBanana();
  }

  else if (selectedCrop == GROUNDNUT)
  {
    evaluateGroundnut();
  }
}


// ================================================================
// STATUS TEXT
// ================================================================

String getStatusText()
{
  switch (currentStatus)
  {
    case STATUS_SAFE:
      return "SAFE";

    case STATUS_WARNING:
      return "WARNING";

    case STATUS_CRITICAL:
      return "CRITICAL";

    case STATUS_ERROR:
      return "SENSOR ERROR";

    default:
      return "UNKNOWN";
  }
}


// ================================================================
// LED + BUZZER
// ================================================================

void setStatusOutputs()
{
  digitalWrite(LED_RED, LOW);
  digitalWrite(LED_GREEN, LOW);
  digitalWrite(LED_YELLOW, LOW);
  digitalWrite(BUZZER_PIN, LOW);


  if (currentStatus == STATUS_SAFE)
  {
    digitalWrite(LED_GREEN, HIGH);
  }

  else if (currentStatus == STATUS_WARNING)
  {
    digitalWrite(LED_YELLOW, HIGH);
  }

  else if (currentStatus == STATUS_CRITICAL)
  {
    digitalWrite(LED_RED, HIGH);
    digitalWrite(BUZZER_PIN, HIGH);
  }

  else if (currentStatus == STATUS_ERROR)
  {
    digitalWrite(LED_RED, HIGH);
    digitalWrite(BUZZER_PIN, HIGH);
  }
}


// ================================================================
// OLED
// ================================================================

void updateOLED()
{
  display.clearDisplay();

  display.setTextColor(SSD1306_WHITE);


  /*
     CROP
  */

  display.setTextSize(1);
  display.setCursor(0, 0);

  display.print("CROP: ");
  display.println(getCropName());


  display.drawLine(
    0,
    11,
    127,
    11,
    SSD1306_WHITE
  );


  /*
     EC
  */

  display.setCursor(0, 16);

  display.print("EC: ");
  display.print(liveEC, 2);
  display.println(" dS/m");


  /*
     MOISTURE
  */

  display.setCursor(0, 28);

  display.print("MOIST: ");
  display.print(liveMoisture, 0);
  display.println("%");


  /*
     STATUS
  */

  display.setCursor(0, 42);

  display.print("STATUS: ");

  display.println(getStatusText());


  /*
     ALERT
  */

  display.setCursor(0, 54);

  if (liveAlert == "NONE")
  {
    display.print("ALERT: NONE");
  }

  else
  {
    display.print("ALERT!");
  }


  display.display();
}


// ================================================================
// SEND VALUES TO BLYNK
// ================================================================

void sendToBlynk()
{
  /*
     V1 -> EC
  */

  Blynk.virtualWrite(
    V1,
    liveEC
  );


  /*
     V2 -> Moisture
  */

  Blynk.virtualWrite(
    V2,
    liveMoisture
  );


  /*
     V4 -> Status STRING
  */

  Blynk.virtualWrite(
    V4,
    getStatusText()
  );
}


// ================================================================
// SEND CRITICAL / WARNING NOTIFICATIONS
// ================================================================

void sendStatusNotification()
{
  /*
     Do not send notification on the very first reading.
     This prevents an immediate notification during startup.
  */

  if (firstSensorReading)
  {
    previousStatus = currentStatus;
    firstSensorReading = false;
    return;
  }


  /*
     Only notify when the status CHANGES.
  */

  if (currentStatus != previousStatus)
  {
    String message =
      getCropName() +
      " | EC: " +
      String(liveEC, 2) +
      " dS/m | Moisture: " +
      String(liveMoisture, 1) +
      "% | " +
      liveAlert;


    /*
       CRITICAL EVENT
    */

    if (currentStatus == STATUS_CRITICAL)
    {
      Blynk.logEvent(
        "critical_alert",
        message
      );

      Serial.println(
        "CRITICAL notification sent."
      );
    }


    /*
       WARNING EVENT
    */

    else if (currentStatus == STATUS_WARNING)
    {
      Blynk.logEvent(
        "soil_warning",
        message
      );

      Serial.println(
        "WARNING notification sent."
      );
    }


    previousStatus = currentStatus;
  }
}


// ================================================================
// HOURLY SOIL HEALTH REPORT
// ================================================================

void sendSoilHealthReport()
{
  String report =
    "Crop: " +
    getCropName() +
    " | EC: " +
    String(liveEC, 2) +
    " dS/m | Moisture: " +
    String(liveMoisture, 1) +
    "% | Status: " +
    getStatusText() +
    " | Alert: " +
    liveAlert;


  /*
     Send report through Blynk event.
  */

  Blynk.logEvent(
    "daily_report",
    report
  );


  Serial.println("--------------------------------");
  Serial.println("SOIL HEALTH REPORT");
  Serial.println(report);
  Serial.println("--------------------------------");


  /*
     Reset hourly timer.
  */

  lastReportTime = millis();
}


// ================================================================
// CROP SELECTION FROM BLYNK
// ================================================================

BLYNK_WRITE(V5)
{
  int newCrop = param.asInt();


  if (
      newCrop >= PADDY &&
      newCrop <= GROUNDNUT
     )
  {
    selectedCrop = newCrop;


    Serial.print(
      "Crop changed to: "
    );

    Serial.println(
      getCropName()
    );


    /*
       Immediately re-evaluate
       the new crop.
    */

    evaluateCrop();

    setStatusOutputs();

    updateOLED();

    sendToBlynk();


    /*
       Reset previous status so that
       the new crop can generate a
       notification if necessary.
    */

    previousStatus = currentStatus;
  }
}


// ================================================================
// BLYNK CONNECTED
// ================================================================

BLYNK_CONNECTED()
{
  /*
     Restore crop selection from Blynk.
  */

  Blynk.syncVirtual(V5);

  Serial.println(
    "Blynk connected."
  );
}


// ================================================================
// READ SENSORS
// ================================================================

void readSensors()
{
  /*
     EC
  */

  liveEC = readEC();


  /*
     MOISTURE
  */

  liveMoisture = readMoisture();


  /*
     Evaluate crop.
  */

  evaluateCrop();


  /*
     Status string.
  */

  liveStatus =
    getStatusText();


  /*
     Physical outputs.
  */

  setStatusOutputs();


  /*
     OLED.
  */

  updateOLED();


  /*
     Blynk.
  */

  sendToBlynk();


  /*
     Notifications.
  */

  sendStatusNotification();


  /*
     Serial Monitor.
  */

  Serial.println("--------------------------------");

  Serial.print("CROP: ");
  Serial.println(getCropName());

  Serial.print("EC: ");
  Serial.print(liveEC, 3);
  Serial.println(" dS/m");

  Serial.print("MOISTURE: ");
  Serial.print(liveMoisture, 1);
  Serial.println(" %");

  Serial.print("STATUS: ");
  Serial.println(liveStatus);

  Serial.print("ALERT: ");
  Serial.println(liveAlert);

  Serial.println("--------------------------------");
}


// ================================================================
// SETUP
// ================================================================

void setup()
{
  Serial.begin(115200);

  delay(500);


  // --------------------------------------------------------------
  // GPIO
  // --------------------------------------------------------------

  pinMode(
    LED_RED,
    OUTPUT
  );

  pinMode(
    LED_GREEN,
    OUTPUT
  );

  pinMode(
    LED_YELLOW,
    OUTPUT
  );

  pinMode(
    BUZZER_PIN,
    OUTPUT
  );


  digitalWrite(
    LED_RED,
    LOW
  );

  digitalWrite(
    LED_GREEN,
    LOW
  );

  digitalWrite(
    LED_YELLOW,
    LOW
  );

  digitalWrite(
    BUZZER_PIN,
    LOW
  );


  // --------------------------------------------------------------
  // ADC
  // --------------------------------------------------------------

  analogReadResolution(12);


  // --------------------------------------------------------------
  // OLED
  // --------------------------------------------------------------

  Wire.begin(
    21,
    22
  );


  if (!display.begin(
        SSD1306_SWITCHCAPVCC,
        OLED_ADDRESS
      ))
  {
    Serial.println(
      "OLED initialization failed!"
    );
  }

  else
  {
    display.clearDisplay();

    display.setTextColor(
      SSD1306_WHITE
    );

    display.setTextSize(1);

    display.setCursor(0, 0);

    display.println(
      "SOIL FERTILITY"
    );

    display.setCursor(0, 12);

    display.println(
      "DEGRADATION MONITOR"
    );

    display.setCursor(0, 28);

    display.println(
      "Starting..."
    );

    display.display();

    delay(1500);
  }


  // --------------------------------------------------------------
  // BLYNK
  // --------------------------------------------------------------

  Serial.println(
    "Connecting to Blynk..."
  );


  Blynk.begin(
    BLYNK_AUTH_TOKEN,
    ssid,
    pass
  );


  Serial.println(
    "Blynk connected."
  );

  Serial.println(
    "SOIL FERTILITY MONITOR STARTED"
  );


  // --------------------------------------------------------------
  // SENSOR READING TIMER
  // --------------------------------------------------------------

  /*
     Read EC and moisture every 2 seconds.
  */

  timer.setInterval(
    2000L,
    readSensors
  );


  // --------------------------------------------------------------
  // BLYNK UPDATE TIMER
  // --------------------------------------------------------------

  /*
     Update dashboard every 5 seconds.
  */

  timer.setInterval(
    5000L,
    sendToBlynk
  );


  // --------------------------------------------------------------
  // INITIAL SENSOR READING
  // --------------------------------------------------------------

  readSensors();


  // --------------------------------------------------------------
  // INITIAL SOIL HEALTH REPORT
  // --------------------------------------------------------------

  /*
     IMPORTANT:
     Send one report immediately after startup.

     This is useful for your project demonstration
     because you don't have to wait one hour.
  */

  delay(1000);

  sendSoilHealthReport();
}


// ================================================================
// LOOP
// ================================================================

void loop()
{
  /*
     Keep Blynk connection alive.
  */

  Blynk.run();


  /*
     Run timers.
  */

  timer.run();


  /*
     Hourly soil health report.
  */

  if (
      millis() - lastReportTime >=
      REPORT_INTERVAL
     )
  {
    sendSoilHealthReport();
  }
}