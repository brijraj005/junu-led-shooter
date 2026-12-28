// LED Shooter by Junu, https://junu.store (Instagram: @junu.store)
// Required Notice: Copyright 2026 Junu (https://junu.store) and contributors
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
#include "Animations.h"
#include <math.h>

namespace {
struct Palette {
  uint8_t n;
  uint32_t c[7];
};
// Strong colours: pale ones all look white on an LED strip. The Junu app shows the same sets.
const Palette SETS[Animations::PALETTES] = {
    {1, {0}},  // the user's own colour
    {7, {0xFF0000, 0xFF7000, 0xFFC800, 0x00FF20, 0x00D0FF, 0x1030FF, 0xA000FF}},
    {5, {0xFF2000, 0xFF6A00, 0xFFB000, 0xFF2060, 0x8020C0}},
    {5, {0x0030FF, 0x0090FF, 0x00E0FF, 0x00FFB0, 0x0050C0}},
    {5, {0x00C020, 0x60FF00, 0xC0E000, 0x00FF70, 0x007030}},
    {5, {0xFF1EBE, 0xA35CFF, 0x00DCFF, 0xFF50D0, 0x6040FF}},
    {4, {0xFF1000, 0xFF5000, 0xFFA000, 0xC00000}},
    {4, {0x80C8FF, 0x2080FF, 0xB0F0FF, 0x1040E0}},
};

uint32_t scale(uint32_t c, uint32_t k) {  // k 0..256
  return ((((c >> 16) & 0xFF) * k >> 8) << 16) | ((((c >> 8) & 0xFF) * k >> 8) << 8) | ((c & 0xFF) * k >> 8);
}

uint32_t brighter(uint32_t a, uint32_t b) {  // per channel max
  uint32_t out = 0;
  for (int sh = 0; sh <= 16; sh += 8) {
    uint32_t x = (a >> sh) & 0xFF, y = (b >> sh) & 0xFF;
    out |= (x > y ? x : y) << sh;
  }
  return out;
}

// A sine lifted to 0..65535, dark at 0, brightest half way; 65536 = one turn.
uint32_t hump(uint32_t phase) {
  static uint16_t table[257];
  if (!table[128])
    for (int i = 0; i <= 256; i++) table[i] = uint16_t(65535 * (0.5f - 0.5f * cosf(i * 6.2831853f / 256)) + 0.5f);
  phase &= 0xFFFF;
  uint32_t i = phase >> 8, f = phase & 0xFF;
  return (table[i] * (256 - f) + table[i + 1] * f) >> 8;
}

uint32_t humpSq(uint32_t phase) {  // squared, 0..256: eyes see the dark end better
  uint32_t s = hump(phase) >> 4;
  return (s * s + (1u << 15)) >> 16;
}

uint32_t turn(uint32_t t, uint32_t period) { return t % period * 65536u / period; }  // period < 65536 ms

uint32_t hash(uint32_t x) {
  x ^= x >> 16;
  x *= 0x45D9F3Bu;
  x ^= x >> 16;
  x *= 0x45D9F3Bu;
  return x ^ (x >> 16);
}

// Smooth random hills, 0..255; both coordinates in 1/256.
uint32_t noise(uint32_t x, uint32_t y) {
  auto at = [](uint32_t i, uint32_t j) { return hash(i * 374761393u + j * 668265263u) & 0xFF; };
  auto ease = [](uint32_t f) { return f * f * (768 - 2 * f) >> 16; };
  uint32_t i = x >> 8, j = y >> 8, fx = ease(x & 0xFF), fy = ease(y & 0xFF);
  uint32_t a = at(i, j) * (256 - fx) + at(i + 1, j) * fx, b = at(i, j + 1) * (256 - fx) + at(i + 1, j + 1) * fx;
  return (a * (256 - fy) + b * fy) >> 16;
}

struct Colors {
  uint8_t set;
  uint32_t own;
  uint32_t pure(uint32_t k) const { return set ? SETS[set].c[k % SETS[set].n] : own; }
  // Anywhere on the ring of colours, blended; 65536 = once around. One colour on its own is shaded instead.
  uint32_t blend(uint32_t pos) const {
    pos &= 0xFFFF;
    if (!set) return scale(own, 14 + (242 * humpSq(pos) >> 8));
    uint32_t x = pos * SETS[set].n, i = x >> 16, f = (x >> 8) & 0xFF, a = pure(i), b = pure(i + 1), out = 0;
    for (int sh = 0; sh <= 16; sh += 8) out |= ((((a >> sh) & 0xFF) * (256 - f) + ((b >> sh) & 0xFF) * f) >> 8) << sh;
    return out;
  }
};

uint32_t flame(uint32_t h) {  // 0..255: dark, red, orange, yellow
  if (h < 90) return (h * 255 / 90) << 16;
  if (h < 190) return 0xFF0000 | ((h - 90) * 110 / 100) << 8;
  return 0xFF0000 | (110 + (h - 190) * 80 / 65) << 8 | (h - 190) * 40 / 65;
}
}  // namespace

void Animations::draw(uint32_t *px, uint16_t n, uint8_t kind, uint8_t palette, uint32_t own, uint8_t speed, uint32_t now) {
  uint32_t dt = now - last_;
  last_ = now;
  speed = speed < 1 ? 1 : speed > 10 ? 10 : speed;
  clock_ += uint64_t(dt > 100 ? 100 : dt) * (16 * 9000 / (9000 - (speed - 1) * 800));
  const uint32_t t = uint32_t(clock_ >> 4);
  const Colors col = {uint8_t(palette < PALETTES ? palette : 0), own};

  switch (kind) {
    case Fade: {
      uint32_t c = col.blend(turn(t, 45000));
      for (uint16_t i = 0; i < n; i++) px[i] = c;
      break;
    }

    case Flow: {
      uint32_t at = turn(t, 14000);
      for (uint16_t i = 0; i < n; i++) px[i] = col.blend(i * 65536u / n - at);
      break;
    }

    case Wave: {
      uint32_t t1 = turn(t, 23000), t2 = turn(t, 31000), t3 = turn(t, 13000);
      for (uint16_t i = 0; i < n; i++) {
        uint32_t a = i * 65536u / n;
        uint32_t c = col.set ? col.blend((hump(a + t1) + hump(2 * a - t2)) / 2) : own;
        px[i] = scale(c, 24 + (232 * humpSq(a * 5 / 2 + t3) >> 8));
      }
      break;
    }

    case Comets: {
      const uint32_t tail = n / 4 < 4 ? 4 : n / 4, lap = (n + tail + 1) * 256;  // 1/256 LED; the tail leaves before the next lap
      const uint64_t run = uint64_t(t) * lap / 12000;
      for (uint16_t i = 0; i < n; i++) px[i] = 0;
      for (uint32_t j = 0; j < 3; j++) {
        uint64_t pos = run + j * lap / 3;
        uint32_t c = col.pure(uint32_t(pos / lap) * 3 + j);
        int32_t head = int32_t(pos % lap) - 256;  // slides in from just off the strip
        for (uint16_t i = 0; i < n; i++) {
          int32_t d = head - i * 256;  // how far behind the head
          uint32_t k = d <= -256 || d >= int32_t(tail * 256) ? 0 : d < 0 ? 256 + d : 256 - d / tail;
          if (k) px[i] = brighter(px[i], scale(c, k * k >> 8));
        }
      }
      break;
    }

    case Twinkle:
      for (uint16_t i = 0; i < n; i++) {
        uint32_t h = hash(i + 1), period = 5000 + h % 6000, tt = t + (h >> 12), cycle = tt / period, x = tt % period;
        uint32_t on = period * 2 / 5;
        px[i] = x < on ? scale(col.pure(hash(i * 7919u + cycle) >> 8), humpSq(x * 65536u / on)) : 0;
      }
      break;

    case Fire:
      for (uint16_t i = 0; i < n; i++) {
        uint32_t v = (noise(i * 48 + 4096, t * 256u / 900) * 2 + noise(i * 130, t * 256u / 420 + 9000)) / 3;
        px[i] = flame(v < 60 ? 12 : v > 200 ? 255 : 12 + (v - 60) * 243 / 140);
      }
      break;

    case Bounce: {
      const uint32_t r = n / 15 < 2 ? 2 : n / 15;
      for (uint16_t i = 0; i < n; i++) px[i] = 0;
      for (uint32_t j = 0; j < 3; j++) {
        int32_t pos = int32_t(uint64_t(hump(turn(t, 9000 + j * 2300) + j * 21845)) * ((n - 1) * 256) >> 16);
        for (uint16_t i = 0; i < n; i++) {
          uint32_t d = uint32_t(pos > i * 256 ? pos - i * 256 : i * 256 - pos);
          uint32_t k = d >= r * 256 ? 0 : 256 - d / r;
          if (k) px[i] = brighter(px[i], scale(col.pure(j * 2), k * k >> 8));
        }
      }
      break;
    }

    default: {  // Breathe
      uint32_t c = scale(col.pure(t / 9000), 10 + (246 * humpSq(turn(t, 9000)) >> 8));
      for (uint16_t i = 0; i < n; i++) px[i] = c;
      break;
    }
  }
}
