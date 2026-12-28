// LED Shooter by Junu, https://junu.store (Instagram: @junu.store)
// Required Notice: Copyright 2026 Junu (https://junu.store) and contributors
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Music sync, pure C++ like the game. The phone listens to the music and sends
// eight loudness bands (bass first, 0..255) plus a beat mark about 30 times a
// second ("v" in core/Input.h); this turns them into light. Four styles:
//   pulse    - a level meter growing from the middle, white kick on the beat
//   spectrum - eight zones along the strip, bass at the player's end
//   comets   - every beat fires a comet down the strip, treble sparkles behind it
//   glow     - the whole strip breathes with the bass, new colour on each beat
#pragma once
#include <stdint.h>
#include "../../config.h"

class Music {
 public:
  static constexpr uint8_t BANDS = 8, STYLES = 4, COMETS = 6;
  static constexpr uint32_t SILENT_MS = 1200;  // no data for this long: idle shimmer

  void reset(uint32_t now);
  void feed(const uint8_t *bands, bool beat, uint32_t now);
  void update(uint32_t now);  // smooths the bands; call before draw
  void draw(uint32_t *px, uint16_t n, uint8_t style, uint32_t now) const;
  bool live(uint32_t now) const { return fed_ && now - lastFeed_ < SILENT_MS; }
  float level() const { return level_; }

 private:
  float target_[BANDS] = {}, band_[BANDS] = {};
  float level_ = 0, bass_ = 0, treble_ = 0, peak_ = 0;
  float hue_ = 0;  // 0..1536, drifts with the music
  bool fed_ = false;
  uint32_t lastFeed_ = 0, lastUpdate_ = 0, beatAt_ = 0;
  struct Comet {
    uint32_t born;
    uint16_t hue;
    float power;
  } comets_[COMETS] = {};
  uint8_t nextComet_ = 0;
};
