// LED Shooter by Junu, https://junu.store (Instagram: @junu.store)
// Required Notice: Copyright 2026 Junu (https://junu.store) and contributors
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Hardware and tuning constants for the ESP32-C3 Super Mini build.
#pragma once
#include <stdint.h>

// ---- wiring ----
constexpr uint8_t PIN_STRIP = 3;  // WS2812 data in
constexpr uint8_t PIN_BUZ_A = 9;  // buzzer leg on GPIO9 (BOOT strap)
constexpr uint8_t PIN_BUZ_B = 8;  // buzzer leg on GPIO8 (also drives the onboard blue LED)

constexpr uint8_t PIN_BUZ_DRV = 4;  // same signal again, for a transistor that switches a 5 V or 12 V buzzer
// Pulse width in % for the buzzer settings off, low, medium, high. Every tone is a pulse train: shorter
// pulses are softer (loudness follows sin(pi * width)), 50 is the loudest.
constexpr uint8_t BUZZER_WIDTH[] = {0, 5, 20, 50};
constexpr uint8_t BUZZER_LEVELS = 4;

// ---- strip ----
constexpr uint16_t MIN_LEDS = 10, MAX_LEDS = 300, DEFAULT_LEDS = 75;

// ---- power ----
// LED budget = supply rating - reserve for the ESP32.
constexpr uint16_t POWER_PROFILE_MA[] = {500, 1000, 2000};
constexpr const char *POWER_PROFILE_NAME[] = {"USB 0.5 A", "1 A", "2 A"};
constexpr uint8_t POWER_PROFILES = 3;
constexpr uint16_t RESERVED_MA = 150;
// WS2812B model: mA per channel at full on, plus quiescent per LED.
constexpr uint32_t MA_R = 16, MA_G = 11, MA_B = 15, MA_IDLE = 1;

// ---- timing ----
constexpr uint32_t FRAME_MS = 16;  // ~60 fps; the DMA needs ~9 ms for MAX_LEDS
constexpr uint32_t STATE_MIN_MS = 50;
constexpr uint32_t SETTINGS_SAVE_DELAY_MS = 1500;

// ---- Bluetooth ----
#define FW_VERSION "3.1"
#define NAME_PREFIX "LEDShooter-"
