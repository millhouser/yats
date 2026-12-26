
bool setClock() {
  if (WiFi.status() != WL_CONNECTED) {
    // Serial.println("NTP sync skipped: Wi-Fi is not connected");
    return false;
  }

  struct timeval previousTime;
  if (gettimeofday(&previousTime, nullptr) != 0) {
    // Serial.println("Could not save current clock before NTP sync");
    return false;
  }

  NTP.end();
  struct timeval invalidTime = {};
  if (settimeofday(&invalidTime, nullptr) != 0) {
    // Serial.println("Could not prepare clock for NTP sync");
    return false;
  }

  NTP.begin(ntpServer1, ntpServer2);
  bool synchronized = NTP.waitSet(60000);
  NTP.end();

  if (!synchronized) {
    if (settimeofday(&previousTime, nullptr) != 0) {
      // Serial.println("NTP sync failed and previous clock could not be restored");
      return false;
    }
    // Serial.println("NTP sync failed; previous clock restored");
    return false;
  }

  // time_t now = time(nullptr);
  // Serial.println("NTP time sync successful");
  // struct tm timeinfo;
  // localtime_r(&now, &timeinfo);
  // Serial.print("Current time: ");
  // Serial.print(asctime(&timeinfo));
  return true;
}
