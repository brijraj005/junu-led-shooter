// LED Shooter by Junu, https://junu.store (Instagram: @junu.store)
// Required Notice: Copyright 2026 Junu (https://junu.store) and contributors
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Persistent settings in NVS. Changes are saved after a short delay so sliders
// don't hammer the flash.
#pragma once
#include <Arduino.h>
#include "../../config.h"

enum class Mode : uint8_t { Game, Anim, Solid, Blast, Music, COUNT };  // saved by number: add at the end
extern const char *const MODE_NAMES[];  // protocol names, by Mode

struct Settings {
  Mode mode = Mode::Game;
  uint8_t bright = 70;  // % of what the supply allows
  uint8_t power = 0;    // index into POWER_PROFILE_MA
  uint8_t vol = 3;      // buzzer: 0 off, 1 low, 2 medium, 3 high
  uint16_t leds = DEFAULT_LEDS;
  bool flip = false;    // true: the player stands at the last LED
  uint32_t best = 0;
  // Light modes
  uint8_t anim = 0;     // game/Animations.h
  uint8_t palette = 1;  // 0 = animColor on its own, then the ready-made sets
  uint32_t animColor = 0x00A0FF;
  uint8_t animSpeed = 5;  // 1 slow .. 10 fast
  uint32_t solidColor = 0xFFB070;
  uint32_t blastColor = 0x30C0FF;  // the energy blob
  bool blastAuto = true;           // fire again by itself
  uint8_t musicStyle = 0;          // game/Music.h: pulse, spectrum, comets, glow

  void load();
  void markDirty(uint32_t now) {
    dirty_ = true;
    dirtyAt_ = now;
  }
  void saveIfDue(uint32_t now);
  void saveNow();
  // Apply "key value" from the phone. Returns false for unknown keys/bad values.
  bool apply(const char *key, const char *val);
  // Settings as a JSON object body (no braces), for the cfg message.
  int toJson(char *buf, int n) const;

 private:
  bool dirty_ = false;
  uint32_t dirtyAt_ = 0;
};
