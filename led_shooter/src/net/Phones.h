// LED Shooter by Junu, https://junu.store (Instagram: @junu.store)
// Required Notice: Copyright 2026 Junu (https://junu.store) and contributors
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// The phones that are connected, over Bluetooth (BleLink).
#pragma once
#include <Arduino.h>
#include <vector>
#include "../../config.h"
#include "../core/Input.h"
#include "BleLink.h"
#include "esp_mac.h"

class Phones {
 public:
  void begin(Input &in) {
    uint8_t mac[6];
    esp_read_mac(mac, ESP_MAC_BT);
    snprintf(name_, sizeof name_, NAME_PREFIX "%02X%02X", mac[4], mac[5]);
    ble_.begin(name_, in);
  }
  void loop() { ble_.loop(); }

  const char *name() const { return name_; }  // what the app shows while it searches
  int count() const { return int(ids_.size()); }
  uint32_t at(int i) const { return ids_[i]; }  // in the order they joined

  void add(uint32_t id) {
    remove(id);
    ids_.push_back(id);
  }
  void remove(uint32_t id) {
    for (size_t i = 0; i < ids_.size(); i++)
      if (ids_[i] == id) {
        ids_.erase(ids_.begin() + i);
        return;
      }
  }

  void sendAll(const char *text) { ble_.sendAll(text); }
  void sendTo(uint32_t id, const char *text) { ble_.sendTo(id, text); }

 private:
  BleLink ble_;
  char name_[32] = "";
  std::vector<uint32_t> ids_;
};
