// LED Shooter by Junu, https://junu.store (Instagram: @junu.store)
// Required Notice: Copyright 2026 Junu (https://junu.store) and contributors
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
#include "Music.h"
#include <math.h>

namespace {
constexpr uint32_t COMET_MS = 900;  // time to cross the strip

uint32_t hue(float hf, float v) {
  if (v <= 0) return 0;
  if (v > 1) v = 1;
  int h = int(hf) % 1536;
  if (h < 0) h += 1536;
  int f = h & 0xFF, r, g, b;
  switch (h >> 8) {
    case 0: r = 255, g = f, b = 0; break;
    case 1: r = 255 - f, g = 255, b = 0; break;
    case 2: r = 0, g = 255, b = f; break;
    case 3: r = 0, g = 255 - f, b = 255; break;
    case 4: r = f, g = 0, b = 255; break;
    default: r = 255, g = 0, b = 255 - f; break;
  }
  return (uint32_t(r * v) << 16) | (uint32_t(g * v) << 8) | uint32_t(b * v);
}

uint32_t add(uint32_t a, uint32_t b) {  // saturating, per channel
  uint32_t out = 0;
  for (int sh = 0; sh <= 16; sh += 8) {
    uint32_t v = ((a >> sh) & 0xFF) + ((b >> sh) & 0xFF);
    out |= (v > 255 ? 255 : v) << sh;
  }
  return out;
}

uint32_t grey(float v) {
  if (v <= 0) return 0;
  uint32_t g = uint32_t((v > 1 ? 1 : v) * 255);
  return (g << 16) | (g << 8) | g;
}
}  // namespace

void Music::reset(uint32_t now) {
  for (uint8_t i = 0; i < BANDS; i++) target_[i] = band_[i] = 0;
  level_ = bass_ = treble_ = peak_ = 0;
  fed_ = false;
  lastUpdate_ = now;
  beatAt_ = now - 10000;
  for (auto &c : comets_) c.power = 0;
}

void Music::feed(const uint8_t *bands, bool beat, uint32_t now) {
  for (uint8_t i = 0; i < BANDS; i++) target_[i] = bands[i] / 255.0f;
  fed_ = true;
  lastFeed_ = now;
  if (!beat) return;
  beatAt_ = now;
  hue_ += 110;
  float p = (target_[0] + target_[1]) * 0.5f;
  comets_[nextComet_] = {now, uint16_t(int(hue_) % 1536), 0.45f + 0.55f * p};
  nextComet_ = (nextComet_ + 1) % COMETS;
}

void Music::update(uint32_t now) {
  float dt = float(now - lastUpdate_);
  lastUpdate_ = now;
  if (dt > 100) dt = 100;
  if (fed_ && now - lastFeed_ > 250)  // the phone went quiet: let everything fall
    for (float &t : target_) t = 0;
  float down = dt / 260.0f;  // rise at once, fall over about a quarter of a second
  float sum = 0;
  for (uint8_t i = 0; i < BANDS; i++) {
    if (target_[i] > band_[i]) band_[i] += (target_[i] - band_[i]) * (dt >= 16 ? 0.8f : dt * 0.05f);
    else band_[i] = band_[i] - down > target_[i] ? band_[i] - down : target_[i];
    sum += band_[i];
  }
  bass_ = (band_[0] + band_[1]) * 0.5f;
  treble_ = (band_[5] + band_[6] + band_[7]) / 3;
  level_ = 0.5f * bass_ + 0.5f * sum / BANDS;
  peak_ = level_ > peak_ ? level_ : peak_ - dt / 1400.0f;
  if (peak_ < 0) peak_ = 0;
  hue_ += dt * 0.03f;
  if (hue_ >= 1536) hue_ -= 1536;
}

void Music::draw(uint32_t *px, uint16_t n, uint8_t style, uint32_t now) const {
  if (!live(now) && level_ < 0.01f) {  // waiting for the phone: a slow, dim shimmer
    for (uint16_t i = 0; i < n; i++) {
      float w = 0.5f + 0.5f * sinf(now * 0.0012f + i * 6.2831853f / n * 2);
      px[i] = hue(1100 + 180 * w, 0.02f + 0.10f * w * w);
    }
    return;
  }
  float sinceBeat = float(now - beatAt_);
  float kick = sinceBeat < 180 ? 1 - sinceBeat / 180 : 0;

  switch (style) {
    case 1: {  // spectrum
      for (uint16_t i = 0; i < n; i++) {
        float pos = float(i) * BANDS / n;
        int b = int(pos);
        float in = fabsf((pos - b) - 0.5f) * 2;  // 0 in the middle of the zone, 1 at its edge
        float v = band_[b], on = v * 1.15f - in;  // each zone fills outward from its middle
        float edge = on * n / (BANDS * 2.0f);     // about one LED of soft edge
        float lit = edge >= 1 ? 1 : edge <= 0 ? 0 : edge;
        px[i] = hue(hue_ + b * 150, lit * (0.15f + 0.85f * v * v) + 0.015f);
      }
      break;
    }

    case 2: {  // comets
      for (uint16_t i = 0; i < n; i++) px[i] = hue(hue_ + 700, 0.03f + 0.10f * bass_ * bass_);
      float len = n * 0.22f + 2;
      for (const Comet &c : comets_) {
        uint32_t t = now - c.born;
        if (c.power <= 0 || t > COMET_MS * 13 / 10) continue;
        float head = float(t) * n / COMET_MS;
        int from = int(head - len) < 0 ? 0 : int(head - len);
        for (int i = from; i <= int(head) && i < n; i++) {
          float k = 1 - (head - i) / len;
          px[i] = add(px[i], hue(c.hue, c.power * k * k * k));
          if (head - i < 1.5f) px[i] = add(px[i], grey(0.5f * c.power));
        }
      }
      uint32_t seed = now / 45;  // treble sparkles
      for (uint16_t i = 0; i < n; i++) {
        uint32_t r = (uint32_t(i + 1) * 2654435761u) ^ (seed * 40503u * 65537u);
        r ^= r >> 15;
        if ((r & 0xFF) < treble_ * 34) px[i] = add(px[i], grey(0.35f + 0.4f * treble_));
      }
      break;
    }

    case 3: {  // glow
      float v = 0.04f + 0.96f * bass_ * bass_;
      uint32_t c = add(hue(hue_, v), grey(kick * kick * 0.25f));
      for (uint16_t i = 0; i < n; i++) px[i] = c;
      break;
    }

    default: {  // pulse
      float mid = (n - 1) * 0.5f, reach = level_ * (mid + 1);
      for (uint16_t i = 0; i < n; i++) {
        float d = fabsf(i - mid), on = reach - d;
        float lit = on >= 1 ? 1 : on <= 0 ? 0 : on;
        px[i] = hue(hue_ + d / (mid + 1) * 420, lit * (0.35f + 0.65f * level_) + 0.01f);
        if (d < kick * n * 0.12f) px[i] = add(px[i], grey(kick * 0.7f));
        if (peak_ > 0.03f && fabsf(d - peak_ * mid) < 0.6f) px[i] = add(px[i], grey(0.45f));
      }
      break;
    }
  }
}
