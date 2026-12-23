# Nixie-style Wi-Fi Clock (ESP32-S3-LCD-3.16)

Landscape clock for the Waveshare ESP32-S3-LCD-3.16, with time synced over Wi-Fi.

## Requirements
- Arduino `esp32` package by Espressif, 3.1.0 or newer
- LVGL 8.3.11 (not v9), with `lv_conf.h` beside the `lvgl` folder

## Board settings
- Board: ESP32S3 Dev Module
- PSRAM: OPI PSRAM
- Flash Size: 16MB
- Partition Scheme: Huge APP

## Setup
1. Copy `wifi_config.example.h` to `wifi_config.h`.
2. Enter your 2.4 GHz Wi-Fi name and password.
3. Upload `DateTimeClock_v2.ino`.

## Credits
Display driver based on Waveshare's demo and Espressif components.