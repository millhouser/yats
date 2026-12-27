
char* dateTimeStr(time_t t) {
  struct tm timeinfo;
  static char dts[20];

  localtime_r(&t, &timeinfo);

  snprintf(dts, sizeof(dts), "%02d.%02d.%04d %02d:%02d",
           timeinfo.tm_mday, timeinfo.tm_mon + 1, timeinfo.tm_year + 1900,
           timeinfo.tm_hour, timeinfo.tm_min);

  return dts;
}

int measure() {
  int ret = 0;

  time_t now = time(nullptr);

  // Force a real sensor read: millis() stops during dormant sleep, so the DHT
  // library's 2 s cache would otherwise keep returning a failed reading.
  float temp = dht.readTemperature(false, true);
  float humi = dht.readHumidity();

  if (isnan(temp) || isnan(humi)) {
    // Serial.println("Lesefehler DHT22!");
    return -1;
  } else {
    current_measurement.time = now;
    current_measurement.temp = temp;
    current_measurement.humi = humi;
  }

  return 0;
}

void addHistoryMeasurement() {
  int index;
  if (historyCount < HISTORY_SIZE) {
    index = (historyStart + historyCount) % HISTORY_SIZE;
    historyCount++;
  } else {
    index = historyStart;
    historyStart = (historyStart + 1) % HISTORY_SIZE;
  }

  measurement_history[index] = {
    static_cast<uint32_t>(current_measurement.time),
    static_cast<int16_t>(lroundf(current_measurement.temp * 10.0f)),
    static_cast<int16_t>(lroundf(current_measurement.humi * 10.0f))
  };
}

void updateHistory24hMinMax() {
  time_t now = time(nullptr);
  time_t cutoff = now > 24 * 60 * 60 ? now - 24 * 60 * 60 : 0;
  bool foundMeasurement = false;

  for (int i = 0; i < historyCount; i++) {
    int index = (historyStart + i) % HISTORY_SIZE;
    const history_measurement& reading = measurement_history[index];
    if (reading.time < cutoff) continue;

    struct measurement sample;
    sample.time = static_cast<time_t>(reading.time);
    sample.temp = reading.tempTenths / 10.0f;
    sample.humi = reading.humiTenths / 10.0f;

    if (!foundMeasurement) {
      min_temp_24h = max_temp_24h = sample;
      min_humi_24h = max_humi_24h = sample;
      foundMeasurement = true;
      continue;
    }

    if (sample.temp < min_temp_24h.temp) min_temp_24h = sample;
    if (sample.temp > max_temp_24h.temp) max_temp_24h = sample;
    if (sample.humi < min_humi_24h.humi) min_humi_24h = sample;
    if (sample.humi > max_humi_24h.humi) max_humi_24h = sample;
  }

  history24hAvailable = foundMeasurement;
}

void resetMinMaxTemp() {
  min_temp = current_measurement;
  max_temp = current_measurement;
}

void resetMinMaxHumi() {
  min_humi = current_measurement;
  max_humi = current_measurement;
}

void setMinMax() {
  // set min_temp
  if ((min_temp.time == 0) || (current_measurement.temp < min_temp.temp)) {
    min_temp = current_measurement;
  }

  // set min_humi
  if ((min_humi.time == 0) || (current_measurement.humi < min_humi.humi)) {
    min_humi = current_measurement;
  }

  // set max_temp
  if ((max_temp.time == 0) || (current_measurement.temp > max_temp.temp)) {
    max_temp = current_measurement;
  }

  // set max_humi
  if ((max_humi.time == 0) || (current_measurement.humi > max_humi.humi)) {
    max_humi = current_measurement;
  }
}