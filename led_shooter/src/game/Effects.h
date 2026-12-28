// LED Shooter by Junu, https://junu.store (Instagram: @junu.store)
// Required Notice: Copyright 2026 Junu (https://junu.store) and contributors
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Light modes, pure C++ like the game (the animations are in Animations.h):
//   solid   - one steady colour
//   blast   - an energy blob charges at the player's end, fires down the strip
//             leaving a fading beam, and flashes on impact (repulsor / kamehameha)
#pragma once
#include <stdint.h>
#include "Shooter.h"  // ShooterListener, Sfx

class Effects {
 public:
  enum class Blast : uint8_t { Idle, Charge, Fire, Impact };
  static constexpr uint32_t CHARGE_MS = 900, IMPACT_MS = 500, AUTO_GAP_MS = 1200;
  static constexpr uint32_t FIRE_MS_PER_LED = 6;  // 75 LEDs -> 0.45 s

  void begin(ShooterListener *listener) { listener_ = listener; }
  void reset(uint32_t now);  // entering blast mode: first automatic blast shortly after
  void blast(uint32_t now);  // start a blast (ignored while one is running)
  void update(uint32_t now, uint16_t leds, bool autoFire);
  Blast blastPhase() const { return blast_; }

  static void drawSolid(uint32_t *px, uint16_t n, uint32_t color);
  void drawBlast(uint32_t *px, uint16_t n, uint32_t color, uint32_t now) const;

 private:
  void sfx(Sfx s) {
    if (listener_) listener_->onSfx(s);
  }
  ShooterListener *listener_ = nullptr;
  Blast blast_ = Blast::Idle;
  uint32_t phaseAt_ = 0, idleSince_ = 0;
  uint16_t leds_ = 75;
};
