// LED Shooter by Junu, https://junu.store (Instagram: @junu.store)
// Required Notice: Copyright 2026 Junu (https://junu.store) and contributors
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// WS2812 output through the SPI peripheral and DMA.
//
// The RMT driver refills its 48-symbol buffer from an interrupt every ~60 us; when
// the Bluetooth controller holds the CPU longer than that, the strip latches half
// a frame and random LEDs flash. Here the whole frame is pre-encoded into one DMA
// buffer (each LED bit = 3 SPI bits at 2.5 MHz: 1 -> 110, 0 -> 100) and the
// hardware clocks it out with no CPU involvement, so interrupts can't corrupt it.
// show() also returns straight away instead of blocking for the 7 ms transfer.
#pragma once
#include <Arduino.h>
#include "driver/spi_master.h"

class Ws2812Spi {
 public:
  Ws2812Spi(uint16_t n, int8_t pin) : n_(n), pin_(pin) {}
  bool begin();
  void setPixelColor(uint16_t i, uint8_t r, uint8_t g, uint8_t b);
  void show();

 private:
  static constexpr uint32_t SPI_HZ = 2500000;   // 0.4 us per SPI bit
  static constexpr size_t RESET_BYTES = 100;  // >= 280 us low (WS2812B latch)
  uint16_t n_;
  int8_t pin_;
  uint8_t *grb_ = nullptr;  // 3 bytes per LED, G R B
  uint8_t *buf_ = nullptr;  // DMA buffer: 9 bytes per LED + reset
  size_t len_ = 0;
  spi_device_handle_t dev_ = nullptr;
  spi_transaction_t t_ = {};
  bool busy_ = false;
};
