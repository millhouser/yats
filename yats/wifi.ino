
bool connectToWiFi(bool startAccessPointOnFailure, bool forceStationMode) {
  if (wifiConnectionInProgress) {
    return isStationConnected() || isAccessPointModeActive();
  }
  wifiConnectionInProgress = true;

  // Serial.println("Connecting to WiFi...");
  if (!WiFi.isPoweredOn() && !WiFi.powerOn(false)) {
    // Serial.println("Could not power on WiFi hardware");
    wifiConnectionInProgress = false;
    return false;
  }
  if (forceStationMode) {
    WiFi.softAPdisconnect();
    WiFi.mode(WIFI_STA);
  }
  WiFi.beginNoBlock(currentSettings.ssid.c_str(), currentSettings.password.c_str());
  unsigned long connectionStartedMillis = millis();
  while (!isStationConnected() && WiFi.isPoweredOn() &&
         millis() - connectionStartedMillis < 10000) {
    processButtons();
    delay(10);
  }
  wifiConnectionInProgress = false;

  if (isStationConnected()) {
    WiFi.aggressiveLowPowerMode();
    // Serial.println("WiFi connected");
    // Serial.print("IP address: ");
    // Serial.println(WiFi.localIP());
    return true;
  }

  // Serial.print("WiFi connection failed (status code ");
  // Serial.print(static_cast<int>(WiFi.status()));
  // Serial.println(")");

  if (startAccessPointOnFailure &&
      (startupInProgress || wifiPermanentMode)) {
    // Serial.println("WiFi connection failed, starting access point mode");
    WiFi.mode(WIFI_AP);
    bool accessPointStarted = WiFi.softAP(currentSettings.ssidAP.c_str());
    // Serial.println(accessPointStarted ? "Access point started" : "Access point start failed");
    return accessPointStarted;
  }
  return false;
}

void startWebServer() {
  if (!webServerRunning) {
    server.begin();
    webServerRunning = true;
  }
}

void stopWebServer() {
  if (webServerRunning) {
    server.stop();
    webServerRunning = false;
  }
}

bool isAccessPointModeActive() {
  return WiFi.isPoweredOn() && WiFi.getMode() == WIFI_AP;
}

bool isStationConnected() {
  return WiFi.isPoweredOn() && WiFi.getMode() != WIFI_AP &&
         WiFi.status() == WL_CONNECTED;
}

void updateCaptivePortal() {
  bool shouldRun = webServerRunning && isAccessPointModeActive() &&
                   !clockTimeValid;
  if (!shouldRun) {
    if (captivePortalRunning) {
      dnsServer.stop();
      captivePortalRunning = false;
    }
    return;
  }

  if (captivePortalRunning) return;

  IPAddress apIp = WiFi.softAPIP();
  if (apIp) {
    captivePortalRunning = dnsServer.start(53, "*", apIp);
  }
}

void turnWifiOff() {
  mqttClient.stop();
  if (!WiFi.powerOff()) {
    // Serial.println("Could not power off WiFi hardware");
  }
}