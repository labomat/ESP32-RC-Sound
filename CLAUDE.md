# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## Project Overview

ESP32-based RC model sound module (version 0.36) by Ziege-One, modified for iBus receiver input. Generates engine sounds synchronized to RC receiver input (iBus or PWM), with up to 9 concurrent audio tracks mixed in real time. Configuration is done via a captive web portal (WiFi AP mode).

**Branch structure:**
- `main` — Ziege-One's upstream original (SBus). Only update via `git fetch upstream && git merge upstream/main`.
- `ibus` — this branch: local iBus variant. Merge from `main` to pick up upstream fixes.

## Build & Flash

```bash
# Compile
arduino-cli compile --fqbn esp32:esp32:esp32 ESP32-RC-Sound/ESP32-RC-Sound.ino

# Upload
arduino-cli upload -p <PORT> --fqbn esp32:esp32:esp32 ESP32-RC-Sound/ESP32-RC-Sound.ino

# Monitor
arduino-cli monitor -p <PORT> -c baudrate=115200
```

**Required libraries**: `FlyskyIBUS`, `WiFi`, `EEPROM`, `SD` (all via arduino-cli / Library Manager), plus the bundled `XT_I2S_Audio` library in this directory.

**Arduino ESP32 core**: 2.0.9

## File Layout

| File | Role |
|------|------|
| `ESP32-RC-Sound/ESP32-RC-Sound.ino` | Main sketch — `setup()`, `loop()`, engine state machine, web config server, EEPROM persistence |
| `ESP32-RC-Sound/XT_I2S_Audio.h` | Audio library headers — `XT_Wav_Class`, `XT_I2S_Class`, `XT_PlayListItem_Class` |
| `ESP32-RC-Sound/XT_I2S_Audio.cpp` | Audio library implementation — I2S driver, WAV parsing, sample mixing |

## Architecture

### Audio Pipeline

`XT_Wav_Class` streams WAV files from SD in 1024-byte chunks and exposes `NextSample()` (returns one L/R pair with speed and volume applied). `XT_I2S_Class` holds a linked list of active `XT_PlayListItem_Class` instances; `MixSamples()` accumulates all of them (32-bit), clips to 16-bit, and `FillBuffer()` writes the result to the I2S hardware at 44100 Hz, 16-bit stereo.

Speed control works by sample skipping/duplication — no true time-stretching.

### Engine State Machine

`OFF → STARTING (start.wav) → RUNNING (loop.wav, speed-controlled) → STOPPING (shut.wav) → OFF`

Throttle changes are smoothed through `ramp_throttle()` before being used to set the WAV playback speed in the `RUNNING` state.

### Input Decoding (`Config()`)

`Config()` maps raw iBus/PWM/GPIO values to boolean trigger flags for each of the 9 sound slots. The encoding in EEPROM:

| Value range | Meaning |
|-------------|---------|
| 0–19 | iBus channel N, low threshold (< 1300 µs) |
| 20–39 | iBus channel N, high threshold (> 1700 µs) |
| 40–49 | PWM pin N, low threshold |
| 50–59 | PWM pin N, high threshold |
| 60–69 | Direct GPIO (HIGH/LOW) |
| 70–77 | Einkanal (single-channel 8-zone decoder) |
| 80–109 | Layer switching (3 layers × 8 channels) |
| 200 | Always ON |
| 999 | Disabled |

### Hardware Pins

Two board revisions selectable via web UI or EEPROM:

| Function | Config V1 | Config V2 |
|----------|-----------|-----------|
| I2S DOUT | GPIO 21 | GPIO 21 |
| I2S LRC | GPIO 25 | GPIO 25 |
| I2S BCLK | GPIO 26 | GPIO 26 |
| SD CS | GPIO 5 | GPIO 5 |
| iBus UART | Serial2 (RX 16) | Serial2 (RX 16) |
| PWM inputs | 16,17,22,0,2,4 | 16,17,14,27,32,33 |
| WiFi config | GPIO 13 (pull LOW) | same |

### EEPROM Layout (132 bytes)

Key offsets (each field is 4 bytes / `int`):
- `4`: speed sound source (throttle channel)
- `8–40`: trigger source for each of the 9 sounds
- `44`: throttle mode (0 = one-direction, 1 = fwd/rev)
- `48–76`: min/max speed, volume per sound
- `92`: repeat-forever bit flags
- `96–116`: Einkanal settings
- `120–124`: throttle ramp rate, dead band
- `128`: hardware config version

### Web UI

WiFi AP: SSID `ESP32-RC-Sound`, password `123456789`, IP `192.168.1.1`.  
Enable by pulling GPIO 13 LOW before power-on. HTTP GET parameters are used for all configuration. Menus 0–8 configure motor + 8 sounds; Menu 9 = advanced (Einkanal/layers); Menu 10 = live debug.

### SD Card WAV Files

Root directory, must be uncompressed PCM, mono or stereo, 8 or 16-bit, ≤ 48 kHz:

```
/loop.wav    — engine loop (speed-controlled)
/start.wav   — engine start
/shut.wav    — engine shutdown
/sound1.wav … /sound8.wav
```
