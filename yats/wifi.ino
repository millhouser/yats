
void connectToWiFi(bool startAccessPointOnFailure, bool forceStationMode) {
  Serial.println("Connecting to WiFi...");
  if (!WiFi.isPoweredOn() && !WiFi.powerOn(false)) {
    Serial.println("Could not power on WiFi hardware");
    return;
  }
  if (forceStationMode) {
    WiFi.softAPdisconnect();
    WiFi.mode(WIFI_STA);
  }
  WiFi.begin(currentSettings.ssid.c_str(), currentSettings.password.c_str());
  int attempts = 0;
  while (WiFi.status() != WL_CONNECTED && attempts < 10) {
    delay(1000);
    Serial.print(".");
    attempts++;
  }
  if (WiFi.status() == WL_CONNECTED) {
    WiFi.aggressiveLowPowerMode();
    Serial.println("WiFi connected");
    Serial.print("IP address: ");
    Serial.println(WiFi.localIP());
  } else if (startAccessPointOnFailure) {
    Serial.println("WiFi connection failed, starting access point mode");
    WiFi.mode(WIFI_AP);
    WiFi.softAP(currentSettings.ssidAP.c_str());
    Serial.println("Access point started");
  } else {
    Serial.println("WiFi connection failed");
  }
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

void turnWifiOff() {
  mqttClient.stop();
  if (!WiFi.powerOff()) {
    Serial.println("Could not power off WiFi hardware");
  }
}