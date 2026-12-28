// LED Shooter by Junu, https://junu.store (Instagram: @junu.store)
// Required Notice: Copyright 2026 Junu (https://junu.store) and contributors
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Logical strip (position 0 = the player's end) -> physical LEDs. Handles the
// strip length, which end the player stands at, brightness and the power cap.
// Sent by SPI + DMA (Ws2812Spi): Bluetooth interrupts would make the usual RMT
// driver flash random LEDs. Always clocks out MAX_LEDS, so anything past the
// chosen length stays dark.
#pragma once
#include "../../config.h"
#include "PowerLimit.h"
#include "Ws2812Spi.h"

class Strip {
 public:
  void begin(uint16_t leds);
  void setLength(uint16_t leds);
  uint16_t length() const { return n_; }
  void setFlip(bool flip) { flip_ = flip; }
  void setBrightness(uint8_t pct) { bright_ = pct; }
  void setBudgetMa(uint16_t supplyMa) { budget_ = supplyMa > RESERVED_MA ? supplyMa - RESERVED_MA : 0; }
  uint16_t budgetMa() const { return budget_; }
  void newPicture() { limit_.reset(); }  // the next frame has nothing to do with the last
  // Show a logical frame of 0xRRGGBB values, px[0] = the player's end.
  void show(const uint32_t *px);

  // Diagnostics for the last frame
  uint32_t estMa = 0, showUs = 0;
  uint8_t capPct = 100;  // the supply's ceiling for this picture: what 100% brightness gives

 private:
  Ws2812Spi px_{MAX_LEDS, PIN_STRIP};
  uint16_t n_ = MAX_LEDS;
  bool flip_ = false;
  uint8_t bright_ = 70;
  PowerLimit limit_;
  uint16_t budget_ = 350;
};
