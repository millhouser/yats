# yats
**y**ET **a**NOTHER **t**EMPERATURE **s**ENSOR (Surprise...)

Sorry for the name. Maybe some day I'll have a better idea and even want to rename the project.

I was bored at home, so I bought a Raspberry Pi Pico 2W (2 Watts? Would be really cool :smirk: ), a Waveshare Pico-OLED-1.3 and one of these DHT22 sensors. Stuck all together and started coding.

## Battery operation

Normal mode enters RP2350 light sleep (`LowPower.sleepUntilPin`) after each successful measurement until the next minute boundary, even if MQTT publishing fails; it retries at the next measurement. The WiFi radio is powered off between measurements, and the web server remains off during sleep. Button B on the LAN information screen still enables the 10-minute always-on mode.

Buttons A (GP15) and B (GP17) both wake the device; the first press only switches the display back on. The library watches a single wake pin, so the sketch sleeps on button A and a falling-edge interrupt on button B forces GP15's interrupt input low (GPIO IRQ override) to end the sleep. No extra wiring is needed.

The date/time screen follows the WLAN information screen. Press B to edit: B increments the highlighted digit and A advances. Advancing from the last time digit to the date applies the time; pressing A on the last date digit applies the date and exits editing.

Light sleep keeps the system timer, `millis()` and the wall clock running, and leaves the USB stack enabled: a connected host stays connected, and without a host the USB clocks are only stopped for the duration of the sleep.

Light sleep requires Arduino-Pico core 6.5.0 or newer, which includes the `LowPower` library.

When YATS is in access-point mode without a valid clock, connecting a phone or computer opens a captive page that sets the clock from that device's browser. No app is needed. After the time is set, the page closes and automatic captive redirection stops. To set the time again, open the settings page and use its manual time-sync link. If the captive page does not open automatically, browse to the access-point IP shown on the display. The captive page is only served in access-point mode; the normal Wi-Fi dashboard is unchanged.

## Web history

The start page charts the last 48 hours. The device keeps up to 10,080 successful readings in RAM (about seven days at one per minute), using about 79 KiB; when full, each new reading replaces the oldest. The history is stored with Unix timestamps and temperature/humidity in tenths, using 8 bytes per reading. `/history` returns the 48-hour chart data, while `/history.json` returns the full history as compact parallel `time`, `temp`, and `humi` arrays. Temperature and humidity entries align by array index; timestamps are Unix seconds. History is not persisted across reboots.
