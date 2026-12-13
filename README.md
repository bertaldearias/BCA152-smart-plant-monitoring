# BCA152 Smart Plant Monitoring System

An ESP32 smart plant monitoring system built with ESP-IDF and FreeRTOS
(through PlatformIO). It reads soil moisture and air temperature/humidity,
classifies the plant condition as DRY, NORMAL, or WET, and notifies the owner
through four Internet services: Gmail, WhatsApp, Telegram, and X.

Course project for BCA152 Microcontrollers, MSU-Iligan Institute of
Technology (Project No. 1).

| Item | Detail |
|------|--------|
| Board | ESP32 DevKit V1 (classic ESP32, PlatformIO board `esp32dev`) |
| Framework | ESP-IDF (`framework = espidf`), no Arduino |
| Soil sensor | Capacitive soil moisture sensor V2.0.0 (analog output) |
| Temperature / humidity | SHT31 (I2C) |
| Notifications | Gmail (SMTP), WhatsApp, Telegram, X |

## Table of Contents
1. [Hardware and GPIO Mapping](#1-hardware-and-gpio-mapping)
2. [Sensor Selection](#2-sensor-selection)
3. [Firmware Architecture (FreeRTOS)](#3-firmware-architecture-freertos)
4. [Soil Moisture Calibration](#4-soil-moisture-calibration)
5. [Notification Channels](#5-notification-channels)
6. [Build Requirements](#6-build-requirements)
7. [Configuration and Secrets](#7-configuration-and-secrets)
8. [Repository Structure](#repository-structure)

---

## 1. Hardware and GPIO Mapping

| Device | Signal | ESP32 pin |
|--------|--------|-----------|
| Capacitive soil sensor | AOUT | GPIO34 (ADC1_CH6) |
| Capacitive soil sensor | VCC | 3V3 |
| Capacitive soil sensor | GND | GND |
| SHT31 | SDA | GPIO21 |
| SHT31 | SCL | GPIO22 |
| SHT31 | VIN | 3V3 |
| SHT31 | GND | GND |

Notes:
- GPIO34 is input-only and on ADC1, which keeps the analog reading usable
  while Wi-Fi is active.
- The SHT31 I2C address is `0x44` by default (`0x45` if the ADDR pin is
  pulled high). It is set by `SHT31_I2C_ADDR` in `components/sht31/sht31.c`.

## 2. Sensor Selection

The project brief specifies a DHT22. This project uses an **SHT31** instead.
It measures the same quantities (temperature and relative humidity), has
typical accuracy of about 0.2 C and 2 %RH, and is also used in another course
project. The SHT31 uses I2C rather than the DHT22 single-wire protocol, so the
firmware uses the ESP-IDF I2C master driver.

## 3. Firmware Architecture (FreeRTOS)

Data flow:

    SHT31 + soil sensor -> sensor_task -> queue -> monitor_task

| Task | Priority | Stack | Role |
|------|----------|-------|------|
| `sensor_task` | 5 | 4096 B | Reads both sensors every 5 s using `vTaskDelayUntil()` and sends one `sensor_reading_t` to the queue |
| `monitor_task` | 4 | 4096 B | Receives readings, converts and classifies soil moisture, confirms state changes |

- **Queue:** `s_reading_queue`, length 10, items are `sensor_reading_t`
  copied by value, so tasks do not share pointers. The sensor task sends with
  zero timeout, so a full queue drops the reading instead of blocking the
  sensing loop.
- **Invalid readings:** each reading carries `climate_valid` and `soil_valid`
  flags. An invalid reading is logged and skipped. It is never treated as a
  normal reading.
- **State confirmation:** a state change is accepted only after 3 successive
  valid readings (`SOIL_CONFIRM_COUNT`).
- **Sampling interval:** 5 seconds.

## 4. Soil Moisture Calibration

A capacitive sensor reads a **higher** raw value when dry and a **lower**
value when wet. The firmware converts the raw ADC value to a 0 to 100 %
moisture index:

    moisture % = (RAW_DRY - raw) / (RAW_DRY - RAW_WET) * 100   (clamped to 0..100)

`RAW_DRY` and `RAW_WET` are defined in `components/monitoring/monitoring.c`.

States use hysteresis so the state does not flicker near a threshold:

| State | Enter | Leave |
|-------|-------|-------|
| DRY | below 30 % | above 35 % |
| WET | above 70 % | below 65 % |
| NORMAL | otherwise | |

## 5. Notification Channels

| Channel | Service | Credentials |
|---------|---------|-------------|
| Gmail | SMTP with a Google App Password | local `.env` |
| Telegram | Telegram Bot API | local `.env` |
| WhatsApp | WhatsApp Cloud API (Meta) | local `.env` |
| X | X API v2 (post creation) | local `.env` |

`test_smtp.py` and `test_telegram.py` are standalone Python scripts used to
verify the Gmail and Telegram credentials with sample data.

## 6. Build Requirements

- Visual Studio Code with the PlatformIO extension
- PlatformIO platform `espressif32` 7.0.1, ESP-IDF 6.0.1,
  toolchain `xtensa-esp-elf` 15.2.0
- ESP32 DevKit V1 and a USB data cable
- Python 3 (only for the Python test scripts)

`platformio.ini`:

    [env:esp32dev]
    platform = espressif32
    board = esp32dev
    framework = espidf
    monitor_speed = 115200

Build, upload, and monitor:

    pio run
    pio run -t upload
    pio device monitor

If the build fails after adding a new component, clean first:

    pio run -t clean
    pio run

## 7. Configuration and Secrets

Wi-Fi passwords, SMTP passwords, API keys, and tokens are never committed.
They are kept in a local `.env` file, which is listed in `.gitignore`.

## Repository Structure

    BCA152-smart-plant-monitoring/
    |-- platformio.ini
    |-- CMakeLists.txt
    |-- src/
    |   |-- CMakeLists.txt
    |   `-- main.c              sensor task, monitor task, queue
    |-- components/
    |   |-- sensors/            soil moisture driver, sensor_data.h
    |   |-- sht31/              SHT31 temperature and humidity driver
    |   `-- monitoring/         calibration, classification, state tracking
    |-- test_smtp.py            Gmail SMTP credential test
    |-- test_telegram.py        Telegram credential test
    `-- README.md               This file