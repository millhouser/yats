# yats
**y**ET **a**NOTHER **t**EMPERATURE **s**ENSOR (Surprise...)

Sorry for the name. Maybe some day I'll have a better idea and even want to rename the project.

I was bored at home, so I bought a Raspberry Pi Pico 2W (2 Watts? Would be really cool :smirk: ), a Waveshare Pico-OLED-1.3 and one of these DHT22 sensors. Stuck all together and started coding.

## Battery operation

Normal mode enters RP2350 dormant sleep after the first successful MQTT publish, with a timed wake at the next minute boundary and either display button able to wake it early. The WiFi radio is powered off between measurements, and the web server remains off during sleep. Button B on the LAN information screen still enables the 10-minute always-on mode.

Dormant sleep is skipped while the USB Serial Monitor is connected, so the console remains available for debugging.

Dormant sleep requires Arduino-Pico core 6.5.0 or newer, which includes the `LowPower` library and Pico SDK low-power APIs.