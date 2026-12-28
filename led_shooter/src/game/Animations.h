// LED Shooter by Junu, https://junu.store (Instagram: @junu.store)
// Required Notice: Copyright 2026 Junu (https://junu.store) and contributors
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// The animations of the Light page, pure C++ like the game.
// Integer maths only: the ESP32-C3 has no floating point unit.
//   breathe - fades in and out, the next colour with every breath
//   fade    - the whole strip drifts from colour to colour
//   flow    - the colours run along the strip
//   wave    - slow curtains of light, like an aurora
//   comets  - three heads with fading tails, a new colour each lap
//   twinkle - single LEDs glint here and there
//   fire    - embers and flames (always in its own colours)
//   bounce  - three glowing balls swing back and forth
#pragma once
#include <stdint.h>

class Animations {
 public:
  enum Kind : uint8_t { Breathe, Fade, Flow, Wave, Comets, Twinkle, Fire, Bounce, KINDS };  // saved by number: add at the end
  // 0 is the user's own colour, then rainbow, sunset, ocean, forest, candy, lava, ice.
  static constexpr uint8_t PALETTES = 8;

  // speed 1 (slow) .. 10 (five times as fast). Changing it never makes the picture jump.
  void draw(uint32_t *px, uint16_t n, uint8_t kind, uint8_t palette, uint32_t own, uint8_t speed, uint32_t now);

 private:
  uint64_t clock_ = 0;  // 1/16 ms at speed 1
  uint32_t last_ = 0;
};
