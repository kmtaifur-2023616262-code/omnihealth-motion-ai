# Wiring Guide

This prototype uses an ESP32 board wired directly to an MPU6050 6-axis IMU module over I2C.

## Pinout

| Component | ESP32 Pin | Notes |
| :--- | :--- | :--- |
| MPU6050 `SDA` | `GPIO 6` | I2C data (`Wire.begin(6, 5)`) |
| MPU6050 `SCL` | `GPIO 5` | I2C clock (`Wire.begin(6, 5)`) |
| MPU6050 `VCC` | `3V3` | Use a stable 3.3V supply |
| MPU6050 `GND` | `GND` | Common ground |

## Sensor Configuration
- **I2C Address:** `0x68`
- **Accelerometer Range:** `±16G` (set for fall detection impact headroom)
- **Gyroscope Range:** `±1000°/s`
- **DLPF Bandwidth:** `21 Hz`
# Wiring Guide

This prototype uses an ESP32 board wired directly to an MPU6050 6-axis IMU module over I2C.

## Pinout

| Component | ESP32 Pin | Notes |
| :--- | :--- | :--- |
| MPU6050 `SDA` | `GPIO 6` | I2C data (`Wire.begin(6, 5)`) |
| MPU6050 `SCL` | `GPIO 5` | I2C clock (`Wire.begin(6, 5)`) |
| MPU6050 `VCC` | `3V3` | Use a stable 3.3V supply |
| MPU6050 `GND` | `GND` | Common ground |

## Sensor Configuration
- **I2C Address:** `0x68`
- **Accelerometer Range:** `±16G` (set for fall detection impact headroom)
- **Gyroscope Range:** `±1000°/s`
- **DLPF Bandwidth:** `21 Hz`
