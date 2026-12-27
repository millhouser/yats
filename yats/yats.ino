#include <SPI.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SH110X.h>
#include <DHT.h>
#include <WiFi.h>
#include <WebServer.h>
#include <LowPower.h>
#include <hardware/gpio.h>
#include <ArduinoMqttClient.h>
#include <LittleFS.h>
#include <ArduinoJson.h> // ArduinoJson by Benoit Blanchon
#include <DNSServer.h>
#include <time.h>
#include <limits.h>
#include <limits>
#include <math.h>
#include <sys/time.h>
#include "html.h"

// installed libraries:
// Adafruit SH110X Library by Adafruit
// Adafruit GFX Library by Adafruit
// DHT sensor library by Adafruit 
// Adafruit Unified Sensor by Adafruit
// ArduinoJson by Benoit Blanchon
// Adafruit BusIO by Adafruit
// ArduinoMqttClient by Arduino

struct Settings {
  String ssid = "home";
  String password = "secretPassword";
  String ssidAP = "yats";
  String mqttServer = "test.mosquitto.org";
  int mqttPort = 1883;
  String mqttTopic = "yats";
  String mqttUsername = "";
  String mqttPassword = "";
};

Settings currentSettings;

// define characters for the display
#define DEG (char)247    // '°' on the display
#define ARROW_UP (char)24
#define ARROW_DOWN (char)25

// configure SPI
#define OLED_MOSI 11
#define OLED_CLK 10
#define OLED_DC 8
#define OLED_CS 9
#define OLED_RST 12

// configure display
#define SCREEN_WIDTH 64  // 21 characters per line
#define SCREEN_HEIGHT 128
Adafruit_SH1107 display(SCREEN_WIDTH, SCREEN_HEIGHT, OLED_MOSI, OLED_CLK, OLED_DC, OLED_RST, OLED_CS);

// configure DHT22
#define DHTPIN 16
#define DHTTYPE DHT22
DHT dht(DHTPIN, DHTTYPE);

// configure keys on display
#define KEY_A 15
#define KEY_B 17
bool keyBpressed = false;

struct ButtonState {
  bool reading = HIGH;
  bool stableState = HIGH;
  unsigned long lastChangeMillis = 0;
};

ButtonState keyAState;
ButtonState keyBState;
bool keyAWakePending = false;
bool keyBWakePending = false;
volatile bool keyBLightSleepWake = false;

// configure web server
WebServer server(80);
bool webServerRunning = false;
DNSServer dnsServer;
bool captivePortalRunning = false;
// MQTT support
WiFiClient wifiClient;
MqttClient mqttClient(wifiClient);

unsigned long lastMqttConnectAttempt = 0;
bool wifiPermanentMode = false;
unsigned long wifiPermanentStartedMillis = 0;
bool displayPermanentMode = false;
bool wifiConnectionInProgress = false;

// define intervalls for the state machine
#define MINUTE_MILLISECONDS 60000
#define RECONNECT_INTERVALL 600000 // milliseconds
#define CLOCK_SYNC_INTERVAL_MS (24UL * 60 * 60 * 1000)
#define CLOCK_SYNC_RETRY_INTERVAL_MS RECONNECT_INTERVALL
#define DISPLAY_TIMEOUT 5000 // milliseconds
#define WIFI_PERMANENT_TIMEOUT 600000 // milliseconds
#define HISTORY_SIZE 10080
#define HISTORY_CHART_SIZE 2880

// for the displayMinMax() function
enum minmax { MINMAX_MIN,
              MINMAX_MAX };

// define struct to store measurement data
struct measurement {
  time_t time = 0;
  float temp = 0.0;
  float humi = 0.0;
};

struct history_measurement {
  uint32_t time;
  int16_t tempTenths;
  int16_t humiTenths;
};

static_assert(sizeof(history_measurement) == 8, "Unexpected history measurement size");

// define measurement variables
struct measurement current_measurement;
struct measurement max_temp;
struct measurement min_temp;
struct measurement max_humi;
struct measurement min_humi;
struct measurement max_temp_24h;
struct measurement min_temp_24h;
struct measurement max_humi_24h;
struct measurement min_humi_24h;
struct history_measurement measurement_history[HISTORY_SIZE];
int historyCount = 0;
int historyStart = 0;
bool history24hAvailable = false;

// configure NTP
const char* ntpServer1 = "pool.ntp.org";
const char* ntpServer2 = "ptbtime1.ptb.de";

// setup state machine
int state = 0;
bool measurementAttempted = false;
time_t lastMeasurementMinute = 0;
unsigned long lastReconnectMillis = 0;
unsigned long lastClockSyncMillis = 0;
unsigned long lastClockSyncAttemptMillis = 0;
bool clockSyncPending = true;
bool clockTimeValid = false;
struct tm dateTimeEdit = {};
uint8_t dateTimeEditDigit = 0;
bool dateTimeEditMode = false;
bool dateTimeEditError = false;
unsigned long DisplayTimeOutMillis = 0;
bool displayOn = true;
bool displayNeedsUpdate = true;
bool startupInProgress = true;

bool checkIntervall(unsigned long &lastMillis, unsigned long intervall) {
  unsigned long currentMillis = millis();
  if (currentMillis - lastMillis >= intervall) {
    lastMillis = currentMillis;
    return true;
  }
  return false;
}

void updateClockSyncDue() {
  if (!clockSyncPending &&
      millis() - lastClockSyncMillis >= CLOCK_SYNC_INTERVAL_MS) {
    clockSyncPending = true;
  }
}

void attemptClockSyncIfDue() {
  unsigned long now = millis();
  if (!clockSyncPending ||
      now - lastClockSyncAttemptMillis < CLOCK_SYNC_RETRY_INTERVAL_MS ||
      !isStationConnected() || dateTimeEditMode) {
    return;
  }

  lastClockSyncAttemptMillis = now;
  if (setClock()) {
    lastClockSyncMillis = millis();
    clockSyncPending = false;
    clockTimeValid = true;
  }
}

void recordClockSet(time_t newTime, bool validDate) {
  if (validDate && !clockTimeValid) {
    historyCount = 0;
    historyStart = 0;
    history24hAvailable = false;
    if (measurementAttempted) {
      current_measurement.time = newTime;
      resetMinMaxTemp();
      resetMinMaxHumi();
    }
    measurementAttempted = false;
  }

  if (validDate) {
    clockTimeValid = true;
    clockSyncPending = false;
  }
  if (clockTimeValid) {
    lastClockSyncMillis = millis();
    lastClockSyncAttemptMillis = lastClockSyncMillis;
  }
  displayNeedsUpdate = true;
}

bool buttonPressed(uint8_t pin, ButtonState &button) {
  bool reading = digitalRead(pin);
  if (reading != button.reading) {
    button.reading = reading;
    button.lastChangeMillis = millis();
  }

  if (millis() - button.lastChangeMillis >= 30 &&
      reading != button.stableState) {
    button.stableState = reading;
    return button.stableState == LOW;
  }
  return false;
}

void setWifiPermanentMode(bool enabled) {
  wifiPermanentMode = enabled;
  wifiPermanentStartedMillis = enabled ? millis() : 0;
  // Serial.println(enabled ? "WiFi permanent mode enabled" : "WiFi normal mode enabled");

  if (state == 5 && displayOn) {
    displayLANInfo();
    displayNeedsUpdate = false;
  }

  if (enabled) {
    if (!isStationConnected() && !wifiConnectionInProgress) {
      connectToWiFi(true, true);
    }
    startWebServer();
  } else {
    stopWebServer();
    turnWifiOff();
  }

  displayNeedsUpdate = true;
}

void keyBLightSleepWakeIsr() {
  keyBLightSleepWake = true;
  // LowPower.sleepUntilPin() watches only KEY_A. Forcing KEY_A's interrupt
  // input low (digitalRead() is unaffected) meets its LOW wake condition.
  gpio_set_irqover(KEY_A, GPIO_OVERRIDE_LOW);
}

void lightSleepUntilNextMeasurement() {
  struct timeval timeBeforeSleep;
  if (gettimeofday(&timeBeforeSleep, nullptr) != 0) {
    // Serial.println("Could not read wall clock before light sleep");
    delay(100);
    return;
  }

  uint32_t elapsedInMinute =
      static_cast<uint32_t>(timeBeforeSleep.tv_sec % 60) * 1000 +
      static_cast<uint32_t>(timeBeforeSleep.tv_usec / 1000);
  uint32_t remaining = MINUTE_MILLISECONDS - elapsedInMinute;
  // The minute may have rolled over since loop() checked it; measure first.
  if (timeBeforeSleep.tv_sec / 60 != lastMeasurementMinute) {
    return;
  }

  keyBLightSleepWake = false;
  attachInterrupt(digitalPinToInterrupt(KEY_B), keyBLightSleepWakeIsr, FALLING);
  // A press that began before the interrupt was armed leaves no edge to catch;
  // the normal debounce in processButtons() handles it instead.
  bool keyBReleased = digitalRead(KEY_B) == HIGH;
  // Light sleep keeps the system timer running, so millis() and the wall clock stay valid.
  int result = keyBReleased ? LowPower.sleepUntilPin(KEY_A, LOW, remaining) : 0;
  detachInterrupt(digitalPinToInterrupt(KEY_B));
  gpio_set_irqover(KEY_A, GPIO_OVERRIDE_NORMAL);

  bool keyBWoke = keyBLightSleepWake;
  bool keyAWoke = keyBReleased && result == 0 && !keyBWoke &&
                  LowPower.wakeReason() == LowPower.WAKE_PIN;

  if (keyAWoke) {
    keyAWakePending = true;
    keyAState.reading = keyAState.stableState = digitalRead(KEY_A);
    keyAState.lastChangeMillis = millis();
  }
  if (keyBWoke) {
    keyBWakePending = true;
    keyBState.reading = keyBState.stableState = digitalRead(KEY_B);
    keyBState.lastChangeMillis = millis();
  }

  if (result != 0) {
    // Serial.print("Light sleep failed: ");
    // Serial.println(result);
    delay(100);
  }
}

void updateDisplay() {
  if (startupInProgress || !displayOn || !displayNeedsUpdate) return;

  switch (state) {
    case 0:
      displayMeasurement();
      break;
    case 1:
      displayMinMaxTemp24h();
      break;
    case 2:
      displayMinMaxHumi24h();
      break;
    case 3:
      displayMinMaxTemp();
      break;
    case 4:
      displayMinMaxHumi();
      break;
    case 5:
      displayLANInfo();
      break;
    case 6:
      displayDateTimeSettings();
      break;
    case 7:
      displayDisplayPermanentMode();
      break;
    default:
      display.clearDisplay();
      display.setCursor(0, 27);
      display.print(state);
      display.display();
  }
  displayNeedsUpdate = false;
}

void processButtons() {
  if (startupInProgress) return;

  if (!dateTimeEditMode &&
      checkIntervall(DisplayTimeOutMillis, DISPLAY_TIMEOUT) &&
      !displayPermanentMode) {
    displayPower(false);
  }

  bool displayWasOn = displayOn;
  bool keyAPressed = buttonPressed(KEY_A, keyAState);
  if (keyAWakePending) {
    keyAPressed = true;
    keyAWakePending = false;
  }

  keyBpressed = buttonPressed(KEY_B, keyBState);
  if (keyBWakePending) {
    keyBpressed = true;
    keyBWakePending = false;
  }

  if (!displayWasOn && (keyAPressed || keyBpressed)) {
    displayPower(true);
  } else if (dateTimeEditMode) {
    if (keyAPressed) {
      advanceDateTimeEditDigit();
      displayNeedsUpdate = true;
      displayPower(true);
    } else if (keyBpressed) {
      incrementDateTimeEditDigit();
      dateTimeEditError = false;
      displayNeedsUpdate = true;
      displayPower(true);
    }
  } else {
    if (keyAPressed) {
      state = state + 1;
      if (state > 7) state = 0;
      displayNeedsUpdate = true;
      displayPower(true);
    }

    if (keyBpressed) {
      displayPower(true);
    }

    if (keyBpressed && state == 3) {
      resetMinMaxTemp();
    } else if (keyBpressed && state == 4) {
      resetMinMaxHumi();
    } else if (keyBpressed && state == 5) {
      setWifiPermanentMode(!wifiPermanentMode);
    } else if (keyBpressed && state == 6) {
      beginDateTimeEdit();
      displayNeedsUpdate = true;
    } else if (keyBpressed && state == 7) {
      displayPermanentMode = !displayPermanentMode;
      displayNeedsUpdate = true;
    }
  }

  updateLANInfoIfChanged();
  updateDisplay();
  keyBpressed = false;
}

void setup() {
  // Serial.begin(115200);
  // unsigned long serialWaitStarted = millis();
  // while (!Serial && millis() - serialWaitStarted < 10000) {
  //   delay(10);
  // }
  // Serial.println("\nYATS: setup gestartet");
  // RP2040::resetReason_t resetReason = rp2040.getResetReason();
  // Serial.print("Reset reason code: ");
  // Serial.println(static_cast<int>(resetReason));

  pinMode(KEY_A, INPUT_PULLUP);
  pinMode(KEY_B, INPUT_PULLUP);

  pinMode(OLED_RST, OUTPUT);
  digitalWrite(OLED_RST, HIGH);

  // Serial.println("YATS: initialisiere Display");
  display.begin(0, true);
  display.setRotation(1);
  display.setContrast(32);
  displayStartupStatus("Display bereit");
  DisplayTimeOutMillis = millis();

  dht.begin();

  displayStartupStatus("Dateisystem laden");
  // Serial.println("YATS: initialisiere LittleFS");
  if (!LittleFS.begin()) {
    // Serial.println("LittleFS Mount Fehler");
  } else {
    // Serial.println("YATS: LittleFS bereit");
    loadSettings();
  }

  bool wifiReady = false;
  while (!wifiReady) {
    displayStartupStatus("WLAN verbinden...");
    // Serial.println("YATS: verbinde WLAN");
    wifiReady = connectToWiFi(true, false);
    if (!wifiReady) {
      displayStartupStatus("WLAN/AP Fehler");
      delay(1000);
    }
  }
  displayStartupStatus(isStationConnected()
                           ? "WLAN bereit"
                           : "Access Point bereit");
  
  // set time zone
  setenv("TZ", "CET-1CEST,M3.5.0,M10.5.0/3", 1);  // Mitteleuropäische Zeit
  tzset();

  displayStartupStatus("Uhr synchronisieren");
  bool clockSet = setClock();
  displayStartupStatus(clockSet ? "Uhr gestellt" : "Uhr nicht verfuegbar");
  unsigned long now = millis();
  lastReconnectMillis = now;
  lastClockSyncMillis = now;
  lastClockSyncAttemptMillis = now;
  clockSyncPending = !clockSet;
  clockTimeValid = clockSet;
  mqttClient.setConnectionTimeout(2000);
  // Try to connect to MQTT broker (if configured)
  displayStartupStatus("MQTT verbinden...");
  connectToMqtt();
  
  resetMinMaxTemp();
  resetMinMaxHumi();

  server.on("/", handleRoot);
  server.on("/dashboard", handleDashboard);
  server.on("/timesync", handleManualTimeSyncPage);
  server.on("/time", HTTP_POST, handleSetTimeFromBrowser);
  server.on("/sensors", handleSensors);
  server.on("/history", handleHistory);
  server.on("/history.json", handleRawHistory);
  server.on("/settingspage", handleSettingsPage);
  server.on("/settings", HTTP_GET, handleGetSettings);
  server.on("/settings", HTTP_POST, handleSaveSettings);
  server.on("/style.css", handleCSS);
  server.on("/generate_204", handleRoot);
  server.on("/gen_204", handleRoot);
  server.on("/hotspot-detect.html", handleRoot);
  server.on("/library/test/success.html", handleRoot);
  server.on("/connecttest.txt", handleRoot);
  server.on("/ncsi.txt", handleRoot);
  server.on("/fwlink", handleRoot);
  server.onNotFound(handleCaptivePortalNotFound);

  displayStartupStatus("Webserver starten");
  startWebServer();
  updateCaptivePortal();

  DisplayTimeOutMillis = millis();
}

void loop() {
  if (wifiPermanentMode &&
      millis() - wifiPermanentStartedMillis >= WIFI_PERMANENT_TIMEOUT) {
    setWifiPermanentMode(false);
  }

  processButtons();

  // Reconnect periodically when WiFi is kept on.
  bool reconnectDue = checkIntervall(lastReconnectMillis, RECONNECT_INTERVALL);
  updateClockSyncDue();
  if (reconnectDue && wifiPermanentMode) {
    connectToWiFi(true, false);
    connectToMqtt();
  }
  if (wifiPermanentMode && !dateTimeEditMode) {
    attemptClockSyncIfDue();
  }

  // Measure immediately at startup, then once at each minute boundary.
  time_t currentMinute = time(nullptr) / 60;
  if (!dateTimeEditMode &&
      (!measurementAttempted || currentMinute != lastMeasurementMinute)) {
    if (startupInProgress) {
      displayStartupStatus("Erste Messung...");
    }
    time_t attemptedMinute = currentMinute;
    int measureResult = measure();
    measurementAttempted = true;
    lastMeasurementMinute = measureResult == 0
                                ? current_measurement.time / 60
                                : attemptedMinute;
    if (measureResult == 0) {
      setMinMax();
      addHistoryMeasurement();
      if (startupInProgress) {
        startupInProgress = false;
        DisplayTimeOutMillis = millis();
      }
      displayNeedsUpdate = true;

      if (wifiPermanentMode) {
        connectToMqtt();
      } else {
        if (!isStationConnected()) {
          connectToWiFi(false, true);
        }
        connectToMqtt();
        attemptClockSyncIfDue();
      }

      // publish measurement over MQTT if connected
      publishMeasurement();

      if (!wifiPermanentMode) {
        stopWebServer();
        turnWifiOff();
      }
    } else if (startupInProgress) {
      displayStartupStatus("Messung fehlgeschl.");
    }
  }

  processButtons();

  updateCaptivePortal();
  if (captivePortalRunning) {
    dnsServer.processNextRequest();
  }
  if (webServerRunning) {
    server.handleClient();
  }

  if (!wifiPermanentMode &&
      !webServerRunning && !displayOn &&
//      !Serial &&
      measurementAttempted && time(nullptr) / 60 == lastMeasurementMinute &&
      digitalRead(KEY_A) == HIGH && digitalRead(KEY_B) == HIGH &&
      keyAState.stableState == HIGH && keyBState.stableState == HIGH) {
    lightSleepUntilNextMeasurement();
  }
}