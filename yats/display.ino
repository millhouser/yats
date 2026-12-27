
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

int daysInMonth(int year, int month) {
  static const int daysPerMonth[] = {31, 28, 31, 30, 31, 30,
                                     31, 31, 30, 31, 30, 31};
  if (month == 2) {
    bool leapYear = year % 4 == 0 && (year % 100 != 0 || year % 400 == 0);
    return leapYear ? 29 : 28;
  }
  return daysPerMonth[month - 1];
}

void beginDateTimeEdit() {
  if (clockTimeValid) {
    time_t now = time(nullptr);
    if (!localtime_r(&now, &dateTimeEdit)) {
      dateTimeEdit = {};
      dateTimeEdit.tm_year = 100;
      dateTimeEdit.tm_mday = 1;
    }
  } else {
    dateTimeEdit = {};
    dateTimeEdit.tm_year = 100;
    dateTimeEdit.tm_mday = 1;
  }
  dateTimeEdit.tm_sec = 0;
  dateTimeEdit.tm_isdst = -1;
  dateTimeEditDigit = 0;
  dateTimeEditError = false;
  dateTimeEditMode = true;
}

void incrementDateTimeEditDigit() {
  static const uint8_t displayPositions[] = {
    0, 1, 3, 4, 6, 7, 9, 10, 12, 13, 14, 15
  };
  char text[17];
  int year = dateTimeEdit.tm_year + 1900;
  snprintf(text, sizeof(text), "%02d:%02d %02d.%02d.%04d",
           dateTimeEdit.tm_hour, dateTimeEdit.tm_min, dateTimeEdit.tm_mday,
           dateTimeEdit.tm_mon + 1, year);
  int oldDigit = text[displayPositions[dateTimeEditDigit]] - '0';

  for (int step = 1; step <= 10; step++) {
    int newDigit = (oldDigit + step) % 10;
    struct tm candidate = dateTimeEdit;

    switch (dateTimeEditDigit) {
      case 0:
        candidate.tm_hour = newDigit * 10 + candidate.tm_hour % 10;
        if (candidate.tm_hour > 23) {
          if (newDigit > 2) continue;
          candidate.tm_hour = newDigit * 10 + 3;
        }
        break;
      case 1:
        candidate.tm_hour = candidate.tm_hour / 10 * 10 + newDigit;
        break;
      case 2:
        candidate.tm_min = newDigit * 10 + candidate.tm_min % 10;
        break;
      case 3:
        candidate.tm_min = candidate.tm_min / 10 * 10 + newDigit;
        break;
      case 4:
        candidate.tm_mday = newDigit * 10 + candidate.tm_mday % 10;
        if (candidate.tm_mday >
            daysInMonth(candidate.tm_year + 1900, candidate.tm_mon + 1)) {
          int largestDay = daysInMonth(candidate.tm_year + 1900,
                                       candidate.tm_mon + 1);
          if (newDigit * 10 > largestDay) continue;
          candidate.tm_mday = largestDay;
        }
        if (candidate.tm_mday == 0) candidate.tm_mday = 1;
        break;
      case 5:
        candidate.tm_mday = candidate.tm_mday / 10 * 10 + newDigit;
        break;
      case 6:
      case 7: {
        int month = candidate.tm_mon + 1;
        if (dateTimeEditDigit == 6) {
          if (newDigit > 1) continue;
          int monthOnes = month % 10;
          if (newDigit == 1 && monthOnes > 2) monthOnes = 2;
          month = newDigit * 10 + monthOnes;
        } else {
          month = month / 10 * 10 + newDigit;
        }
        if (month == 0) month = 1;
        if (month > 12) continue;
        candidate.tm_mon = month - 1;
        break;
      }
      default: {
        int digitIndex = dateTimeEditDigit - 8;
        int placeValue = digitIndex == 0 ? 1000
                         : digitIndex == 1 ? 100
                         : digitIndex == 2 ? 10
                                           : 1;
        int yearDigit = year / placeValue % 10;
        int updatedYear = year + (newDigit - yearDigit) * placeValue;
        if (digitIndex == 0) {
          updatedYear = year < 2000 ? 2000 : 1970;
        } else if (digitIndex == 1) {
          updatedYear = 2000;
        } else if (updatedYear < 1970) {
          updatedYear = 1970;
        } else if (updatedYear > 2099) {
          updatedYear = 2000;
        }
        candidate.tm_year = updatedYear - 1900;
        break;
      }
    }

    int candidateYear = candidate.tm_year + 1900;
    int month = candidate.tm_mon + 1;
    int daysThisMonth = daysInMonth(candidateYear, month);
    if (dateTimeEditDigit >= 6 && dateTimeEditDigit <= 11 &&
        candidate.tm_mday > daysThisMonth) {
      candidate.tm_mday = daysThisMonth;
    }
    if (candidate.tm_hour > 23 || candidate.tm_min > 59 ||
        candidate.tm_mday < 1 || candidate.tm_mday > daysThisMonth) {
      continue;
    }

    dateTimeEdit = candidate;
    dateTimeEditError = false;
    return;
  }
}

void advanceDateTimeEditDigit() {
  if (dateTimeEditDigit == 3 || dateTimeEditDigit == 11) {
    time_t updatedTime;
    if (!setLocalDateTime(dateTimeEdit, updatedTime)) {
      dateTimeEditError = true;
      return;
    }
    recordClockSet(updatedTime, dateTimeEditDigit == 11);
  }

  if (dateTimeEditDigit == 11) {
    dateTimeEditMode = false;
    dateTimeEditError = false;
    measurementAttempted = false;
    return;
  }

  dateTimeEditDigit++;
  dateTimeEditError = false;
}

void displayDateTimeSettings() {
  static const uint8_t displayPositions[] = {
    0, 1, 3, 4, 6, 7, 9, 10, 12, 13, 14, 15
  };
  struct tm shownTime;
  if (dateTimeEditMode) {
    shownTime = dateTimeEdit;
  } else if (!clockTimeValid) {
    shownTime = {};
    shownTime.tm_year = 100;
    shownTime.tm_mday = 1;
  } else {
    time_t now = time(nullptr);
    if (!localtime_r(&now, &shownTime)) {
      shownTime = {};
      shownTime.tm_year = 100;
      shownTime.tm_mday = 1;
    }
  }

  char text[17];
  snprintf(text, sizeof(text), "%02d:%02d %02d.%02d.%04d",
           shownTime.tm_hour, shownTime.tm_min, shownTime.tm_mday,
           shownTime.tm_mon + 1, shownTime.tm_year + 1900);

  display.clearDisplay();
  display.setCursor(0, 0);
  display.print("Datum / Uhrzeit");
  display.setCursor(0, 18);
  display.print(text);
  if (dateTimeEditMode) {
    uint8_t position = displayPositions[dateTimeEditDigit];
    display.fillRect(position * 6, 18, 6, 8, SH110X_WHITE);
    display.setTextColor(SH110X_BLACK);
    display.setCursor(position * 6, 18);
    display.print(text[position]);
    display.setTextColor(SH110X_WHITE);
    display.setCursor(0, 36);
    if (dateTimeEditError) {
      display.print("Uhr konnte nicht");
      display.setCursor(0, 46);
      display.print("gesetzt werden");
    } else {
      display.print("B:+1   A:weiter");
      display.setCursor(0, 46);
      display.print(dateTimeEditDigit < 4
                        ? "A->Datum: Uhrzeit"
                        : "A am Ende: Datum");
    }
  } else {
    display.setCursor(0, 36);
    display.print(clockTimeValid ? "B: bearbeiten" : "Uhr nicht gestellt");
    display.setCursor(0, 46);
    display.print("A: naechste Seite");
  }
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