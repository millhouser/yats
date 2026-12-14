#include <SPI.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SH110X.h>
#include <DHT.h>
#include <WiFi.h>
#include <WebServer.h>
#include <ArduinoMqttClient.h>
#include <LittleFS.h>
#include <ArduinoJson.h> // ArduinoJson by Benoit Blanchon
#include <time.h>
#include <limits.h>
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

// configure web server
WebServer server(80);
// MQTT support
WiFiClient wifiClient;
MqttClient mqttClient(wifiClient);

unsigned long lastMqttConnectAttempt = 0;

// define intervalls for the state machine
#define MEASUREMENT_INTERVALL 5000 // milliseconds
#define RECONNECT_INTERVALL 600000 // milliseconds
#define DISPLAY_TIMEOUT 5000 // milliseconds
#define HISTORY_SIZE 360

// for the displayMinMax() function
enum minmax { MINMAX_MIN,
              MINMAX_MAX };

// define struct to store measurement data
struct measurement {
  time_t time = 0;
  float temp = 0.0;
  float humi = 0.0;
};

// define measurement variables
struct measurement current_measurement;
struct measurement max_temp;
struct measurement min_temp;
struct measurement max_humi;
struct measurement min_humi;
struct measurement measurement_history[HISTORY_SIZE];
int historyCount = 0;
int historyStart = 0;

// configure NTP
const char* ntpServer1 = "pool.ntp.org";
const char* ntpServer2 = "ptbtime1.ptb.de";
const long gmtOffset_sec = 3600;
const int daylightOffset_sec = 3600;

// setup state machine
int state = 0;
unsigned long lastMeasurementMillis = 0;
unsigned long lastReconnectMillis = 0;
unsigned long DisplayTimeOutMillis = 0;
bool displayOn = true;

bool checkIntervall(unsigned long &lastMillis, unsigned long intervall) {
  unsigned long currentMillis = millis();
  if (currentMillis - lastMillis >= intervall) {
    lastMillis = currentMillis;
    return true;
  }
  return false;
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

void setup() {
  Serial.begin(115200);
  unsigned long serialWaitStarted = millis();
  while (!Serial && millis() - serialWaitStarted < 10000) {
    delay(10);
  }
  Serial.println("\nYATS: setup gestartet");

  pinMode(KEY_A, INPUT_PULLUP);
  pinMode(KEY_B, INPUT_PULLUP);

  pinMode(OLED_RST, OUTPUT);
  digitalWrite(OLED_RST, HIGH);

  Serial.println("YATS: initialisiere Display");
  display.begin(0, true);
  display.setRotation(1);
  display.setContrast(64);
  displaySplashScreen();

  dht.begin();

  Serial.println("YATS: initialisiere LittleFS");
  if (!LittleFS.begin()) {
    Serial.println("LittleFS Mount Fehler");
    return;
  } else {
    Serial.println("YATS: LittleFS bereit");
    loadSettings();
  }

  Serial.println("YATS: verbinde WLAN");
  connectToWiFi();
  
  configTime(gmtOffset_sec, daylightOffset_sec, ntpServer1, ntpServer2);
  // set time zone
  setenv("TZ", "CET-1CEST,M3.5.0,M10.5.0/3", 1);  // Mitteleuropäische Zeit
  tzset();

  setClock();
  // Try to connect to MQTT broker (if configured)
  connectToMqtt();
  
  resetMinMaxTemp();
  resetMinMaxHumi();

  server.on("/", handleRoot);
  server.on("/sensors", handleSensors);
  server.on("/history", handleHistory);
  server.on("/settingspage", handleSettingsPage);
  server.on("/settings", HTTP_GET, handleGetSettings);
  server.on("/settings", HTTP_POST, handleSaveSettings);
  server.on("/style.css", handleCSS);

  server.begin();

  DisplayTimeOutMillis = millis();
}

void loop() {
  // do a regular reconnect an update clock
  if (checkIntervall(lastReconnectMillis, RECONNECT_INTERVALL)) {
    connectToWiFi();
    connectToMqtt();
    setClock();
  }

  // do the measurement regularly
  if (checkIntervall(lastMeasurementMillis, MEASUREMENT_INTERVALL)) {
    if (measure() == 0) {
      setMinMax();
      addHistoryMeasurement();
      // publish measurement over MQTT if connected
      publishMeasurement();
    }
  }

  // turn off display after timeout
  if (checkIntervall(DisplayTimeOutMillis, DISPLAY_TIMEOUT)) {
    displayPower(false);
  }

  if (buttonPressed(KEY_A, keyAState)) {
    state = state + 1;
    if (state > 3) state = 0;
    displayPower(true);
  }

  keyBpressed = buttonPressed(KEY_B, keyBState);
  if (keyBpressed) {
    displayPower(true);
  }

  switch (state) {
    case 0:  //NORMAL:
      displayMeasurement();
      break;
    case 1:  // MIN_TEMP + MAX_TEMP
      displayMinMaxTemp();
      if (keyBpressed) {
        resetMinMaxTemp();
      }
      break;
    case 2:  // MIN_HUMI + MAX_HUMI
      displayMinMaxHumi();
      if (keyBpressed) {
        resetMinMaxHumi();
      }
      break;
    case 3:  //IP_ADDRESS:
      displayLANInfo();
      break;
    default:
      display.clearDisplay();
      display.setCursor(0, 27);
      display.print(state);
      display.display();
  }

  keyBpressed = false;

  server.handleClient();
}