#include <SPI.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SH110X.h>
#include <DHT.h>
#include <WiFi.h>
#include <WebServer.h>
#include <LowPower.h>
#include <hardware/gpio.h>
#include <hardware/powman.h>
#include <hardware/structs/io_bank0.h>
#include <pico/aon_timer.h>
#include <ArduinoMqttClient.h>
#include <LittleFS.h>
#include <ArduinoJson.h> // ArduinoJson by Benoit Blanchon
#include <time.h>
#include <limits.h>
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

// configure web server
WebServer server(80);
bool webServerRunning = false;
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
#define CLOCK_SYNC_INTERVAL_MS (24ULL * 60 * 60 * 1000)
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
uint64_t lastReconnectAonMillis = 0;
uint64_t lastClockSyncAonMillis = 0;
uint64_t lastClockSyncAttemptAonMillis = 0;
bool clockSyncPending = true;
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

bool checkPowmanTimerInterval(uint64_t &lastMillis, uint64_t interval) {
  uint64_t currentMillis = powman_timer_get_ms();
  if (currentMillis - lastMillis >= interval) {
    lastMillis = currentMillis;
    return true;
  }
  return false;
}

void updateClockSyncDue() {
  if (!clockSyncPending &&
      powman_timer_get_ms() - lastClockSyncAonMillis >= CLOCK_SYNC_INTERVAL_MS) {
    clockSyncPending = true;
  }
}

void attemptClockSyncIfDue() {
  uint64_t now = powman_timer_get_ms();
  if (!clockSyncPending ||
      now - lastClockSyncAttemptAonMillis < CLOCK_SYNC_RETRY_INTERVAL_MS ||
      WiFi.status() != WL_CONNECTED) {
    return;
  }

  lastClockSyncAttemptAonMillis = now;
  if (setClock()) {
    lastClockSyncAonMillis = powman_timer_get_ms();
    clockSyncPending = false;
  }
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
    if (WiFi.status() != WL_CONNECTED && !wifiConnectionInProgress) {
      connectToWiFi(true, true);
    }
    startWebServer();
  } else {
    stopWebServer();
    turnWifiOff();
  }

  displayNeedsUpdate = true;
}

void configureDormantButtonWake(bool enabled) {
  const uint8_t buttons[] = { KEY_A, KEY_B };
  for (uint8_t pin : buttons) {
    gpio_acknowledge_irq(pin, GPIO_IRQ_EDGE_FALL);
    gpio_set_dormant_irq_enabled(pin, GPIO_IRQ_EDGE_FALL, enabled);
  }
}

bool dormantButtonWakeOccurred(uint8_t pin) {
  uint32_t event = GPIO_IRQ_EDGE_FALL << (4 * (pin % 8));
  bool occurred =
      (io_bank0_hw->dormant_wake_irq_ctrl.ints[pin / 8] & event) != 0;
  gpio_acknowledge_irq(pin, GPIO_IRQ_EDGE_FALL);
  gpio_set_dormant_irq_enabled(pin, GPIO_IRQ_EDGE_FALL, false);
  return occurred;
}

void dormantUntilNextMeasurement() {
  struct timeval timeBeforeSleep;
  if (gettimeofday(&timeBeforeSleep, nullptr) != 0) {
    // Serial.println("Could not read wall clock before dormant sleep");
    delay(100);
    return;
  }

  uint32_t elapsedInMinute =
      static_cast<uint32_t>(timeBeforeSleep.tv_sec % 60) * 1000 +
      static_cast<uint32_t>(timeBeforeSleep.tv_usec / 1000);
  uint32_t remaining = MINUTE_MILLISECONDS - elapsedInMinute;
  if (remaining <= 20) {
    delay(remaining);
    return;
  }

  configureDormantButtonWake(true);
  uint64_t aonTimeBeforeSleep = powman_timer_get_ms();
  int result = LowPower.dormantFor(remaining);
  uint64_t sleptMillis = powman_timer_get_ms() - aonTimeBeforeSleep;
  keyAWakePending = dormantButtonWakeOccurred(KEY_A);
  keyBWakePending = dormantButtonWakeOccurred(KEY_B);

  // Serial.print("Dormant wake reason: ");
  // Serial.println(
  //     LowPower.wakeReason() == LowPower.WAKE_PIN ? "pin"
  //     : LowPower.wakeReason() == LowPower.WAKE_TIMER ? "timer"
  //                                                      : "none");
  // Serial.print("Dormant result: ");
  // Serial.println(result);
  // Serial.print("Dormant elapsed ms: ");
  // Serial.println(static_cast<unsigned long>(sleptMillis));

  if (keyAWakePending) {
    keyAState.reading = keyAState.stableState = digitalRead(KEY_A);
    keyAState.lastChangeMillis = millis();
  }
  if (keyBWakePending) {
    keyBState.reading = keyBState.stableState = digitalRead(KEY_B);
    keyBState.lastChangeMillis = millis();
  }

  if (result != 0) {
    // Serial.print("Dormant sleep failed: ");
    // Serial.println(result);
    delay(100);
    return;
  }

  uint64_t totalMicros =
      static_cast<uint64_t>(timeBeforeSleep.tv_usec) + (sleptMillis % 1000) * 1000;
  timeBeforeSleep.tv_sec += static_cast<time_t>(sleptMillis / 1000 + totalMicros / 1000000);
  timeBeforeSleep.tv_usec = static_cast<suseconds_t>(totalMicros % 1000000);
  if (settimeofday(&timeBeforeSleep, nullptr) != 0) {
    // Serial.println("Could not restore wall clock after dormant sleep");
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

  if (checkIntervall(DisplayTimeOutMillis, DISPLAY_TIMEOUT) &&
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
  } else {
    if (keyAPressed) {
      state = state + 1;
      if (state > 6) state = 0;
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
      displayPermanentMode = !displayPermanentMode;
      displayNeedsUpdate = true;
    }
  }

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
  // Keep the OLED bus idle during dormant; floating SPI/reset lines can corrupt its controller state.
  LowPower.keepPins((1ULL << KEY_A) | (1ULL << KEY_B) |
                    (1ULL << OLED_MOSI) | (1ULL << OLED_CLK) |
                    (1ULL << OLED_DC) | (1ULL << OLED_CS) | (1ULL << OLED_RST));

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
  displayStartupStatus(WiFi.status() == WL_CONNECTED
                           ? "WLAN bereit"
                           : "Access Point bereit");
  
  // set time zone
  setenv("TZ", "CET-1CEST,M3.5.0,M10.5.0/3", 1);  // Mitteleuropäische Zeit
  tzset();

  displayStartupStatus("Uhr synchronisieren");
  bool clockSet = setClock();
  displayStartupStatus(clockSet ? "Uhr gestellt" : "Uhr nicht verfuegbar");
  aon_timer_start_with_timeofday();
  uint64_t aonNow = powman_timer_get_ms();
  lastReconnectAonMillis = aonNow;
  lastClockSyncAonMillis = aonNow;
  lastClockSyncAttemptAonMillis = aonNow;
  clockSyncPending = !clockSet;
  mqttClient.setConnectionTimeout(2000);
  // Try to connect to MQTT broker (if configured)
  displayStartupStatus("MQTT verbinden...");
  connectToMqtt();
  
  resetMinMaxTemp();
  resetMinMaxHumi();

  server.on("/", handleRoot);
  server.on("/sensors", handleSensors);
  server.on("/history", handleHistory);
  server.on("/history.json", handleRawHistory);
  server.on("/settingspage", handleSettingsPage);
  server.on("/settings", HTTP_GET, handleGetSettings);
  server.on("/settings", HTTP_POST, handleSaveSettings);
  server.on("/style.css", handleCSS);

  displayStartupStatus("Webserver starten");
  startWebServer();

  DisplayTimeOutMillis = millis();
}

void loop() {
  if (wifiPermanentMode &&
      millis() - wifiPermanentStartedMillis >= WIFI_PERMANENT_TIMEOUT) {
    setWifiPermanentMode(false);
  }

  processButtons();

  // Reconnect periodically when WiFi is kept on.
  bool reconnectDue =
      checkPowmanTimerInterval(lastReconnectAonMillis, RECONNECT_INTERVALL);
  updateClockSyncDue();
  if (reconnectDue && wifiPermanentMode) {
    connectToWiFi(true, false);
    connectToMqtt();
  }
  if (wifiPermanentMode) {
    attemptClockSyncIfDue();
  }

  // Measure immediately at startup, then once at each minute boundary.
  time_t currentMinute = time(nullptr) / 60;
  if (!measurementAttempted || currentMinute != lastMeasurementMinute) {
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
        if (WiFi.status() != WL_CONNECTED) {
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

  if (webServerRunning) {
    server.handleClient();
  }

  if (!wifiPermanentMode &&
      !webServerRunning && !displayOn &&
//      !Serial &&
      measurementAttempted && time(nullptr) / 60 == lastMeasurementMinute &&
      digitalRead(KEY_A) == HIGH && digitalRead(KEY_B) == HIGH &&
      keyAState.stableState == HIGH && keyBState.stableState == HIGH) {
    dormantUntilNextMeasurement();
  }
}