// LED Shooter by Junu, https://junu.store (Instagram: @junu.store)
// Required Notice: Copyright 2026 Junu (https://junu.store) and contributors
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
#include "Ws2812Spi.h"
#include "esp_heap_caps.h"

namespace {
// One LED byte -> 24 SPI bits (MSB first): 1 -> 110, 0 -> 100.
uint32_t encode(uint8_t v) {
  uint32_t out = 0;
  for (int b = 7; b >= 0; b--) out = (out << 3) | ((v >> b) & 1 ? 0b110 : 0b100);
  return out;
}
uint32_t table[256];
}  // namespace

bool Ws2812Spi::begin() {
  for (int i = 0; i < 256; i++) table[i] = encode(uint8_t(i));
  len_ = size_t(n_) * 9 + RESET_BYTES;
  grb_ = static_cast<uint8_t *>(calloc(size_t(n_) * 3, 1));
  buf_ = static_cast<uint8_t *>(heap_caps_calloc(len_, 1, MALLOC_CAP_DMA));
  if (!grb_ || !buf_) return false;

  spi_bus_config_t bus = {};
  bus.mosi_io_num = pin_;
  bus.miso_io_num = -1;
  bus.sclk_io_num = -1;
  bus.quadwp_io_num = -1;
  bus.quadhd_io_num = -1;
  bus.max_transfer_sz = int(len_);
  if (spi_bus_initialize(SPI2_HOST, &bus, SPI_DMA_CH_AUTO) != ESP_OK) return false;

  spi_device_interface_config_t dev = {};
  dev.clock_speed_hz = SPI_HZ;
  dev.mode = 0;
  dev.spics_io_num = -1;
  dev.queue_size = 1;
  if (spi_bus_add_device(SPI2_HOST, &dev, &dev_) != ESP_OK) return false;
  return true;
}

void Ws2812Spi::setPixelColor(uint16_t i, uint8_t r, uint8_t g, uint8_t b) {
  if (i >= n_ || !grb_) return;
  uint8_t *p = grb_ + i * 3;
  p[0] = g;
  p[1] = r;
  p[2] = b;
}

void Ws2812Spi::show() {
  if (!dev_) return;
  if (busy_) {  // the previous frame (sent ~20 ms ago) is long done; collect it
    spi_transaction_t *done;
    spi_device_get_trans_result(dev_, &done, portMAX_DELAY);
    busy_ = false;
  }
  uint8_t *o = buf_;
  for (size_t i = 0; i < size_t(n_) * 3; i++) {
    uint32_t e = table[grb_[i]];
    *o++ = uint8_t(e >> 16);
    *o++ = uint8_t(e >> 8);
    *o++ = uint8_t(e);
  }
  // the tail of buf_ stays zero: the latch / reset gap
  t_ = {};
  t_.length = len_ * 8;
  t_.tx_buffer = buf_;
  if (spi_device_queue_trans(dev_, &t_, 0) == ESP_OK) busy_ = true;
}
