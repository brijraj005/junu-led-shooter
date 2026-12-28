// LED Shooter by Junu, https://junu.store (Instagram: @junu.store)
// Required Notice: Copyright 2026 Junu (https://junu.store) and contributors
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// How strongly to drive a frame, plain C++.
//
// The supply sets a ceiling, and brightness is a share of that ceiling: 100% is as
// bright as this supply can make this picture, and every step below it is visibly
// dimmer. (Limiting after applying the brightness made 10% to 100% look the same
// for a white strip, which hits a USB port's limit at 9%.)
//
// The ceiling drops at once when a picture needs more, but only creeps back up, so
// something that swells and fades keeps its shape instead of being flattened.
#pragma once
#include <math.h>
#include <stdint.h>

class PowerLimit {
 public:
  static constexpr uint32_t FULL = 65535, RECOVER_MS = 12000;

  void reset() { fresh_ = true; }  // a new picture: forget what the last one needed

  // load: mA x 255 this frame would draw undimmed. roomMa: what the LEDs may draw.
  // Returns 0..FULL, never more than the supply allows.
  uint32_t scale(uint32_t load, uint32_t roomMa, uint8_t brightPct, uint32_t now) {
    uint64_t c = load ? uint64_t(roomMa) * 255u * FULL / load : FULL;
    uint32_t cap = c > FULL ? FULL : uint32_t(c), dt = now - last_;
    last_ = now;
    if (fresh_ || cap < cap_) cap_ = cap;
    else cap_ += uint32_t(uint64_t(cap - cap_) * (dt > RECOVER_MS ? RECOVER_MS : dt) / RECOVER_MS);
    fresh_ = false;
    return uint32_t(uint64_t(cap_) * share(brightPct) / FULL);
  }
  uint32_t cap() const { return cap_; }

  // Eyes notice steps at the dark end far more, so the slider bends: 50% drives a third.
  static uint32_t share(uint8_t pct) { return uint32_t(powf((pct > 100 ? 100 : pct) / 100.0f, 1.6f) * FULL); }

 private:
  uint32_t cap_ = FULL, last_ = 0;
  bool fresh_ = true;
};

// A colour as picked on a screen, for LEDs. Screens bend their values (2.2), LEDs don't:
// sent as it is, orange comes out yellow and every mixed colour too pale.
inline uint32_t screenToLed(uint32_t rgb) {
  uint32_t out = 0;
  for (int s = 16; s >= 0; s -= 8) out |= uint32_t(lroundf(powf(((rgb >> s) & 0xFF) / 255.0f, 2.2f) * 255.0f)) << s;
  return out;
}

// One LED channel at a 16-bit scale. The part below one LED step is spread over
// neighbouring LEDs, so colours stay right and small brightness steps still show.
inline uint8_t ledLevel(uint8_t value, uint32_t scale, uint16_t led) {
  static const uint8_t SPREAD[8] = {16, 144, 80, 208, 48, 176, 112, 240};
  uint32_t v = uint32_t(value) * scale / 256u;  // 8.8 fixed point
  uint32_t out = (v >> 8) + ((v & 0xFF) > SPREAD[led & 7]);
  if (!out && value >= 128 && scale) out = 1;  // the lowest setting still lights every LED
  return uint8_t(out > 255 ? 255 : out);
}
