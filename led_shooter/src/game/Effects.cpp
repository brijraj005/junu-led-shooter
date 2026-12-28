// LED Shooter by Junu, https://junu.store (Instagram: @junu.store)
// Required Notice: Copyright 2026 Junu (https://junu.store) and contributors
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
#include "Effects.h"
#include <math.h>

namespace {
uint32_t scalef(uint32_t c, float f) {
  if (f <= 0) return 0;
  if (f > 1) f = 1;
  uint32_t r = uint32_t(((c >> 16) & 0xFF) * f), g = uint32_t(((c >> 8) & 0xFF) * f), b = uint32_t((c & 0xFF) * f);
  return (r << 16) | (g << 8) | b;
}

// Blend toward white: the hot core of the energy blob.
uint32_t whiten(uint32_t c, float f) {
  uint32_t out = 0;
  for (int sh = 0; sh <= 16; sh += 8) {
    float v = float((c >> sh) & 0xFF);
    out |= uint32_t(v + (255 - v) * f) << sh;
  }
  return out;
}

uint32_t brighter(uint32_t a, uint32_t b) {  // per channel max
  uint32_t out = 0;
  for (int sh = 0; sh <= 16; sh += 8) {
    uint32_t x = (a >> sh) & 0xFF, y = (b >> sh) & 0xFF;
    out |= (x > y ? x : y) << sh;
  }
  return out;
}
}  // namespace

void Effects::reset(uint32_t now) {
  blast_ = Blast::Idle;
  idleSince_ = now - AUTO_GAP_MS + 300;  // first automatic blast shortly after entering the mode
}

void Effects::blast(uint32_t now) {
  if (blast_ != Blast::Idle) return;
  blast_ = Blast::Charge;
  phaseAt_ = now;
  sfx(Sfx::Charge);
}

void Effects::update(uint32_t now, uint16_t leds, bool autoFire) {
  leds_ = leds;
  uint32_t t = now - phaseAt_;
  switch (blast_) {
    case Blast::Idle:
      if (autoFire && now - idleSince_ >= AUTO_GAP_MS) blast(now);
      break;
    case Blast::Charge:
      if (t >= CHARGE_MS) {
        blast_ = Blast::Fire;
        phaseAt_ = now;
        sfx(Sfx::Blast);
      }
      break;
    case Blast::Fire:
      if (t >= uint32_t(leds_) * FIRE_MS_PER_LED) {
        blast_ = Blast::Impact;
        phaseAt_ = now;
        sfx(Sfx::Impact);
      }
      break;
    case Blast::Impact:
      if (t >= IMPACT_MS) {
        blast_ = Blast::Idle;
        idleSince_ = now;
      }
      break;
  }
}

void Effects::drawSolid(uint32_t *px, uint16_t n, uint32_t color) {
  for (uint16_t i = 0; i < n; i++) px[i] = color;
}

void Effects::drawBlast(uint32_t *px, uint16_t n, uint32_t color, uint32_t now) const {
  for (uint16_t i = 0; i < n; i++) px[i] = 0;
  const uint32_t core = whiten(color, 0.6f);
  float t = float(now - phaseAt_);
  float flicker = 0.85f + 0.15f * sinf(now * 0.09f) * sinf(now * 0.023f);

  switch (blast_) {
    case Blast::Idle:  // a faint ember where the next blast will form
      px[0] = scalef(color, 0.10f);
      break;

    case Blast::Charge: {  // the blob grows and brightens at the player's end
      float k = t / CHARGE_MS;
      float radius = 1 + 5 * k;
      for (uint16_t i = 0; i < n && i <= radius; i++) {
        float fall = 1 - i / (radius + 1);
        px[i] = scalef(i == 0 ? core : color, (0.25f + 0.75f * k) * fall * flicker);
      }
      break;
    }

    case Blast::Fire: {  // bright head racing away, leaving a glowing beam
      float head = t / FIRE_MS_PER_LED;
      for (uint16_t i = 0; i < n && i <= head; i++) {
        float d = head - i;
        float b = powf(0.86f, d);
        if (b < 0.22f) b = 0.22f;
        px[i] = scalef(d < 1.5f ? core : color, b * flicker);
      }
      for (uint16_t i = 0; i < 3 && i < n; i++) px[i] = brighter(px[i], scalef(color, 0.5f - 0.15f * i));
      break;
    }

    case Blast::Impact: {  // beam fades, the far end flashes
      float k = t / IMPACT_MS;
      if (k > 1) k = 1;
      for (uint16_t i = 0; i < n; i++) px[i] = scalef(color, 0.22f * (1 - k));
      for (uint16_t j = 0; j < 6 && j < n; j++) {
        uint16_t i = n - 1 - j;
        px[i] = brighter(px[i], scalef(whiten(color, 1 - k), (1 - k) * (1 - j / 6.0f)));
      }
      break;
    }
  }
}
