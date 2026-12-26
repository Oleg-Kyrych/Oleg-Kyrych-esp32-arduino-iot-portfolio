# ESP32 / Arduino IoT Portfolio

A collection of ESP32 and Arduino practice/projects focused on IoT, smart-home automation, and embedded prototyping.  
This repository is prepared as a portfolio showcase (public-safe): Wi-Fi/MQTT credentials in code are replaced with placeholders.

## Highlights
- **ESP32 + Wi-Fi web interfaces** (device configuration/control panels)
- **MQTT integration** for remote control and telemetry
- **RFID access/control experiments** (MFRC522)
- **RGB/RGBW LED controllers** (PWM, timers, schedules, web/MQTT control)
- **Stepper/servo control** (28BYJ-48, feeder/lock prototypes)
- **Sensors/monitoring** (PZEM energy monitor prototype)
- **Bluetooth experiments** (BT Serial, A2DP audio)

## Project folders
- `esp32_blink_led/` — basic ESP32 LED blink
- `esp32_pzem_energy_monitor/` — PZEM-004T energy monitoring prototype (ESP32)
- `esp32_relay_mqtt_web/` — relay control via web + MQTT
- `esp32_rfid_mqtt_reader/` — RFID reader (MFRC522) with MQTT publishing
- `esp32_rfid_mqtt_webconfig/` — RFID + MQTT with web configuration
- `esp32_rgbw_led_web_schedule/` — RGBW LED controller with web UI and schedule
- `esp32_rgbw_led_web_schedule_api/` — RGBW LED controller with web UI/schedule/API
- `esp32_rgbw_pwm_mqtt_timer/` — RGBW PWM control with MQTT and timer
- `esp32_rgbw_pwm_mqtt_timer_manual/` — RGBW PWM MQTT timer (manual mode variant)
- `esp32_rgbw_led_mqtt_async_web/` — RGBW LED controller with MQTT + async web UI
- `esp32_pet_feeder_servo/` — servo-based pet feeder prototype with web settings
- `esp32_buzzer_beep/` — simple buzzer/beep sketch
- `esp32_bluetooth_a2dp_speaker/` — ESP32 Bluetooth A2DP speaker experiment
- `esp32_stepper_28byj48_test/` — 28BYJ-48 stepper test
- `esp32_stepper_28byj48_speed_control/` — 28BYJ-48 speed control
- `esp32_wifi_tcp_status_server/` — Wi-Fi TCP status/server experiment
- `esp32_wifi_tcp_client_led/` — Wi-Fi TCP client with LED status
- `esp32_bt_serial_client/` — ESP32 Bluetooth Serial client
- `esp32_bt_serial_client_v2/` — ESP32 Bluetooth Serial client (variant)
- `arduino_servo_password_lock/` — Arduino password lock prototype (servo/LCD/buttons)
- `cursuwa/` — coursework project (kept as-is)
- `cursuwa_copy_20241204001730/` — coursework backup copy
- `duplom/` — diploma project (kept as-is)
- `duplom_crok/` — diploma-related step/gate control prototype
- `duplom_rfid/` — diploma-related RFID prototype

## Tech stack
- **Boards:** ESP32, Arduino (depending on project)
- **Languages:** C/C++ (Arduino framework)
- **Networking:** Wi-Fi, HTTP web server, MQTT, TCP
- **Peripherals:** MFRC522 RFID, PZEM-004T, relays, servos, stepper motors, RGBW LEDs, buzzer
- **Tools:** Arduino IDE / Arduino CLI (project-dependent)

## Setup notes
1. Open a project folder in Arduino IDE (or use Arduino CLI).
2. Install required libraries for that specific sketch (e.g. `PubSubClient`, `MFRC522`, `ESP32Servo`, `ArduinoJson`, `Preferences`, etc.).
3. Replace placeholders in the sketch:
   - `YOUR_WIFI_SSID`
   - `YOUR_WIFI_PASSWORD`
   - `YOUR_MQTT_HOST` / `YOUR_SERVER_IP`
4. Select the correct board/port and upload.

## Security / privacy
- Real credentials were removed and replaced with placeholders before publishing.
- Do not commit real Wi-Fi passwords, MQTT credentials, or private network addresses.

## Purpose
This repository documents my hands-on embedded/IoT learning and prototyping progress for portfolio and resume review.
