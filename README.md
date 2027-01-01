# Omnihealth Motion AI

An ESP32-C3 edge AI motion and fall-monitoring prototype combining an MPU6050 IMU, an Edge Impulse classifier (`Omnihealth_Motion_AI_inferencing.h`), a state-machine fall detector, and a SoftAP WebSocket dashboard (`Omni_Advanced_AI`).

## Features
- **Fall detection state machine:** Freefall (`< 4.0 m/s²`), impact (`> 28.0 m/s²`), and 2-second immobility verification with recovery on movement
- **Tiered activity pipeline:** Instant resting check, 25 Hz × 2 s (8-feature) buffering, Edge Impulse inference, impact filtering, and 3-window majority voting
- **Live web UI:** Hosted over ESP32 SoftAP (`http://192.168.4.1`) with WebSocket streaming on port `81` for `RESTING`, `WALKING`, `RUNNING`, `UNCERTAIN`, and `FALL DETECTED`

## Hardware
- ESP32-C3 SuperMini / Dev board (`WiFi.h`, `WebServer.h`, `WebSocketsServer.h`)
- MPU6050 IMU (`±16G` accelerometer, `±1000°/s` gyro, 21 Hz DLPF, `SDA = GPIO 6`, `SCL = GPIO 5`)

| ESP32-C3 | MPU6050 Module |
| :---: | :---: |
| ![ESP32-C3](esp32_c3_SM.jpg) | ![MPU6050](6axis.webp) |

See [docs/wiring.md](docs/wiring.md) for pin connections.

## Installation & Setup (Required)
1. Download the exported Edge Impulse Arduino library `.zip` file (`ei-omnihealth_motion_ai-arduino-1.0.1-impulse...zip`) included in the root of this repository.
2. Open **Arduino IDE** → **Sketch** → **Include Library** → **Add .ZIP Library...** and select the downloaded `.zip` file.
3. Also install `Adafruit MPU6050`, `Adafruit Unified Sensor`, and `WebSockets` (by Markus Sattler) from the Arduino Library Manager.
4. Select your ESP32-C3 board, open the `.ino` sketch, and upload.

## Dataset Files
All raw motion recording CSVs (`Basaa.csv`, `Basaa_running .csv`, `Basaa_walking .csv`, `Faeid_waliking.csv`, `Jogging.csv`, `Running .csv`, `Sumu1.csv`, `Sumu2.csv`, `walking(2).csv`, `walking.csv.csv`) are included in the repository root for reference and retraining.

## Known Limitations & Caveats
- Default SoftAP credentials (`Omni_Advanced_AI` / `password123`) and `WIFI_POWER_2dBm` are hardcoded for local testing.
- `INTERVAL_MS` uses `1000 / 25` (`40 ms`) and `raw_feature_get_data()` does not bounds-check `offset + length`.
- Fall alert `return` exits `loop()` early before `server.handleClient()` / `webSocket.loop()` on that tick (handled on the next cycle).
