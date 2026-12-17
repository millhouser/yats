
void displaySplashScreen() {
  display.clearDisplay();
  display.setTextSize(5);
  display.setTextColor(SH110X_WHITE);
  display.setCursor(3, 6);
  display.print("yats");
  display.display();
  //  delay(1000);
}

void displayMeasurement() {
  display.clearDisplay();
  display.setTextSize(2);
  display.setCursor(9, 0);
  display.printf("%.1f%cC", current_measurement.temp, DEG);

  display.setCursor(87, 9);
  display.setTextSize(1);
  display.printf("%.1f%%", current_measurement.humi);

  display.setTextSize(1);
  display.setCursor(15, 18);

  display.printf(dateTimeStr(current_measurement.time));

  display.setCursor(0, 36);
  display.printf("min:%.1f%cC,max:%.1f%cC", min_temp.temp, DEG, max_temp.temp, DEG);
  display.setCursor(0, 45);
  display.printf("min:%.1f%%, max:%.1f%%", min_humi.humi, max_humi.humi);
  display.display();
}

void displayMinMaxTemp() {
  display.clearDisplay();

  display.setCursor(0, 9);
  display.printf("min. Temp.:   %.1f%cC", min_temp.temp, DEG);
  display.setCursor(0, 18);
  display.printf(" %s", dateTimeStr(min_temp.time));

  display.setCursor(0, 36);
  display.printf("max. Temp.:   %.1f%cC", max_temp.temp, DEG);
  display.setCursor(0, 45);
  display.printf(" %s", dateTimeStr(max_temp.time));

  display.display();
}

void displayMinMaxHumi() {
  display.clearDisplay();

  display.setCursor(0, 9);
  display.printf("min. Feuchte: %.1f%%", min_humi.humi);
  display.setCursor(0, 18);
  display.printf(" %s", dateTimeStr(min_humi.time));

  display.setCursor(0, 36);
  display.printf("max. Feuchte: %.1f%%", max_humi.humi);
  display.setCursor(0, 45);
  display.printf(" %s", dateTimeStr(max_humi.time));

  display.display();
}

void displayLANInfo() {
  display.clearDisplay();
  display.setCursor(0, 0);
  display.print("WLAN-Informationen:");
  display.setCursor(0, 18);
  display.print("IP: ");
  if (WiFi.status() == WL_CONNECTED) {
    display.print(WiFi.localIP());
  } else if (wifiPermanentMode) {
    display.print(WiFi.softAPIP());
  } else {
    display.print("offline");
  }
  display.setCursor(0, 27);
  display.print("SSID: ");
  if (WiFi.status() == WL_CONNECTED) {
    display.print(WiFi.SSID());
  } else {
    display.print(wifiPermanentMode ? currentSettings.ssidAP : currentSettings.ssid);
  }
  display.setCursor(0, 36);
  display.print(wifiPermanentMode ? "WiFi: ON (10 min)" : "WiFi: normal");
  display.setCursor(0, 45);
  display.print(wifiPermanentMode ? "B: normal mode" : "B: WiFi on 10 min");
  display.display();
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