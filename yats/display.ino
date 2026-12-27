
void displayStartupStatus(const char* status) {
  display.clearDisplay();
  display.setTextSize(5);
  display.setTextColor(SH110X_WHITE);
  display.setCursor(3, 6);
  display.print("yats");
  display.setTextSize(1);
  display.setCursor(0, 54);
  display.print(status);
  display.display();
}

void displayMeasurement() {
  display.clearDisplay();
  display.setTextSize(2);
  display.setCursor(0, 0);
  display.printf("%5.1f%cC", current_measurement.temp, DEG);

  display.setCursor(87, 9);
  display.setTextSize(1);
  display.printf("%5.1f%%", current_measurement.humi);

  display.setTextSize(1);
  display.setCursor(15, 18);

  display.printf(dateTimeStr(current_measurement.time));

  display.setCursor(0, 36);
  display.printf("%c%6.1f%cC %c%6.1f%cC",
                 ARROW_DOWN, min_temp.temp, DEG,
                 ARROW_UP, max_temp.temp, DEG);

  display.setCursor(0, 45);
  display.printf("%c%6.1f%%  %c%6.1f%%",
                 ARROW_DOWN, min_humi.humi, ARROW_UP, max_humi.humi);
  display.display();
}

void displayMinMaxTemp() {
  display.clearDisplay();

  display.setCursor(0, 12);
  display.printf("%c%6.1f%cC", ARROW_DOWN, min_temp.temp, DEG);
  display.setCursor(0, 21);
  display.printf(" %s", dateTimeStr(min_temp.time));

  display.setCursor(0, 34);
  display.printf("%c%6.1f%cC", ARROW_UP, max_temp.temp, DEG);
  display.setCursor(0, 43);
  display.printf(" %s", dateTimeStr(max_temp.time));

  display.display();
}

void displayMinMaxTemp24h() {
  updateHistory24hMinMax();
  display.clearDisplay();
  display.setCursor(0, 0);
  display.print("Min/Max Temp. 24h");

  if (history24hAvailable) {
    display.setCursor(0, 12);
    display.printf("%c%6.1f%cC", ARROW_DOWN, min_temp_24h.temp, DEG);
    display.setCursor(0, 21);
    display.printf(" %s", dateTimeStr(min_temp_24h.time));
    display.setCursor(0, 34);
    display.printf("%c%6.1f%cC", ARROW_UP, max_temp_24h.temp, DEG);
    display.setCursor(0, 43);
    display.printf(" %s", dateTimeStr(max_temp_24h.time));
  } else {
    display.setCursor(0, 27);
    display.print("Keine Messwerte");
  }

  display.display();
}

void displayMinMaxHumi() {
  display.clearDisplay();

  display.setCursor(0, 12);
  display.printf("%c%6.1f%%", ARROW_DOWN, min_humi.humi);
  display.setCursor(0, 21);
  display.printf(" %s", dateTimeStr(min_humi.time));

  display.setCursor(0, 34);
  display.printf("%c%6.1f%%", ARROW_UP, max_humi.humi);
  display.setCursor(0, 43);
  display.printf(" %s", dateTimeStr(max_humi.time));

  display.display();
}

void displayMinMaxHumi24h() {
  updateHistory24hMinMax();
  display.clearDisplay();
  display.setCursor(0, 0);
  display.print("Min/Max Feuchte 24h");

  if (history24hAvailable) {
    display.setCursor(0, 12);
    display.printf("%c%6.1f%%", ARROW_DOWN, min_humi_24h.humi);
    display.setCursor(0, 21);
    display.printf(" %s", dateTimeStr(min_humi_24h.time));
    display.setCursor(0, 34);
    display.printf("%c%6.1f%%", ARROW_UP, max_humi_24h.humi);
    display.setCursor(0, 43);
    display.printf(" %s", dateTimeStr(max_humi_24h.time));
  } else {
    display.setCursor(0, 27);
    display.print("Keine Messwerte");
  }

  display.display();
}

void displayLANInfo() {
  bool stationConnected = isStationConnected();
  bool accessPointActive = isAccessPointModeActive();
  display.clearDisplay();
  display.setCursor(0, 0);
  display.print("WLAN-Informationen:");
  display.setCursor(0, 10);
  display.print("IP: ");
  if (stationConnected) {
    display.print(WiFi.localIP());
  } else if (accessPointActive) {
    display.print(WiFi.softAPIP());
  } else {
    display.print("offline");
  }
  display.setCursor(0, 19);
  display.print("SSID: ");
  if (stationConnected) {
    display.print(WiFi.SSID());
  } else if (accessPointActive) {
    display.print(currentSettings.ssidAP);
  } else {
    display.print(currentSettings.ssid);
  }
  display.setCursor(0, 28);
  display.print(wifiPermanentMode ? "WiFi: ON (10 min)" : "WiFi: normal");
  display.setCursor(0, 37);
  display.print(wifiPermanentMode ? "B: normal mode" : "B: WiFi on 10 min");
  display.display();
}

void updateLANInfoIfChanged() {
  if (state != 5 || !displayOn) return;

  static bool initialized = false;
  static int lastStatus;
  static IPAddress lastIp;
  static String lastSsid;
  static bool lastWifiPermanentMode;
  static bool lastAccessPointActive;

  int currentStatus = WiFi.status();
  bool stationConnected = isStationConnected();
  bool accessPointActive = isAccessPointModeActive();
  IPAddress currentIp(0, 0, 0, 0);
  if (stationConnected) {
    currentIp = WiFi.localIP();
  } else if (accessPointActive) {
    currentIp = WiFi.softAPIP();
  }

  bool changed = !initialized || currentStatus != lastStatus ||
                 currentIp != lastIp ||
                 wifiPermanentMode != lastWifiPermanentMode ||
                 accessPointActive != lastAccessPointActive ||
                 (!stationConnected &&
                  (accessPointActive ? currentSettings.ssidAP : currentSettings.ssid) != lastSsid);
  if (changed) {
    String currentSsid = stationConnected
                             ? WiFi.SSID()
                             : (accessPointActive ? currentSettings.ssidAP : currentSettings.ssid);
    displayNeedsUpdate = true;
    lastStatus = currentStatus;
    lastIp = currentIp;
    lastSsid = currentSsid;
    lastWifiPermanentMode = wifiPermanentMode;
    lastAccessPointActive = accessPointActive;
    initialized = true;
  }
}

void displayDisplayPermanentMode() {
  display.clearDisplay();
  display.setCursor(0, 9);
  display.print(displayPermanentMode ? "Display perm.: ON" : "Display perm.: OFF");
  display.setCursor(0, 27);
  display.print(displayPermanentMode ? "B: OFF" : "B: ON");
  display.display();
}

void displayPower(bool powerState) {
  if (powerState) {
    if (!displayOn) {
      display.oled_command(SH110X_DISPLAYON);
      displayOn = true;
    }
    displayNeedsUpdate = true;
    DisplayTimeOutMillis = millis();
  } else {
    if (displayOn) {
      display.oled_command(SH110X_DISPLAYOFF);
      displayOn = false;
    }
  }
}