// LED Shooter by Junu, https://junu.store (Instagram: @junu.store)
// Required Notice: Copyright 2026 Junu (https://junu.store) and contributors
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Non-blocking buzzer sequencer driven by an esp_timer. Detects the buzzer type
// at boot so a later buzzer swap just works:
//  - active buzzer: on/off gating and "gated pitch" (pulses on the + pin)
//  - passive piezo / magnetic: true tones, differential drive across both pins
// Volume is the width of the pulses. A steady level can't be made softer that way, so below
// "high" an active buzzer's own tone is replaced by a pulsed one near the same pitch.
#pragma once
#include <Arduino.h>
#include "esp_timer.h"
#include "Sfx.h"

class Sound {
 public:
  enum class Kind : uint8_t { Active, Piezo, Coil };
  struct Step {
    uint16_t hz;  // 0 = silence, NATIVE = buzzer's own pitch (active) / 2.7 kHz (passive)
    uint16_t ms;  // 0 ends the sequence
  };
  static constexpr uint16_t NATIVE = 1;

  void begin();
  void play(Sfx s);
  void setVolume(uint8_t level);  // 0 off .. 3 high (BUZZER_WIDTH in config.h)
  Kind kind() const { return kind_; }
  const char *kindName() const;
  uint8_t plusPin() const { return plus_; }

 private:
  Kind kind_ = Kind::Active;
  uint8_t plus_ = 8, minus_ = 9;
  uint8_t vol_ = 3;
  esp_timer_handle_t timer_ = nullptr;
  const Step *volatile seq_ = nullptr;
  volatile uint8_t idx_ = 0, prio_ = 0;

  void detect();
  void attach();
  void out(uint16_t hz);
  void advance();
  static void onTimer(void *arg) { static_cast<Sound *>(arg)->advance(); }
};
