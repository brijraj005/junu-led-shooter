// LED Shooter by Junu, https://junu.store (Instagram: @junu.store)
// Required Notice: Copyright 2026 Junu (https://junu.store) and contributors
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
#include "Strip.h"

void Strip::begin(uint16_t leds) {
  if (!px_.begin()) Serial.println("[strip] SPI/DMA setup failed");
  setLength(leds);
  px_.show();  // blank every LED a strip of MAX_LEDS could have
}

void Strip::setLength(uint16_t leds) {
  n_ = leds;
  for (uint16_t i = 0; i < MAX_LEDS; i++) px_.setPixelColor(i, 0, 0, 0);
}

void Strip::show(const uint32_t *px) {
  uint32_t t0 = micros();

  // Current at full scale in mA x 255: sum(channel value x mA per channel).
  uint32_t load = 0;
  for (uint16_t i = 0; i < n_; i++) {
    uint32_t c = px[i];
    load += ((c >> 16) & 0xFF) * MA_R + ((c >> 8) & 0xFF) * MA_G + (c & 0xFF) * MA_B;
  }
  uint32_t idle = uint32_t(n_) * MA_IDLE;
  uint32_t scale = limit_.scale(load, budget_ > idle ? budget_ - idle : 0, bright_, millis());
  capPct = uint8_t(limit_.cap() * 100u / PowerLimit::FULL);

  uint32_t drawn = 0;
  for (uint16_t i = 0; i < n_; i++) {
    uint32_t c = px[i];
    uint8_t r = ledLevel(c >> 16, scale, i), g = ledLevel(c >> 8, scale, i), b = ledLevel(c, scale, i);
    px_.setPixelColor(flip_ ? n_ - 1 - i : i, r, g, b);
    drawn += r * MA_R + g * MA_G + b * MA_B;
  }
  px_.show();
  estMa = idle + drawn / 255;
  showUs = micros() - t0;
}
