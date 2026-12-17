# Tasktracker

## Open Tasks

## Completed Tasks

### Task-01.A Turn off web server by default

After startup, the existing behavior remains until the first successful MQTT publish. After that, normal mode turns off the web server and WiFi, enabling WiFi only for MQTT sends and turning it off afterward. Button B on the LAN information screen enables WiFi and the web server for 10 minutes or returns to normal mode. Permanent mode also retries MQTT connections while WiFi is on.