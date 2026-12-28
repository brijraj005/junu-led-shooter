// LED Shooter by Junu, https://junu.store (Instagram: @junu.store)
// Required Notice: Copyright 2026 Junu (https://junu.store) and contributors
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// The Bluetooth link to the Junu app. Text lines both ways, see core/Input.h.
//
// One GATT service, Nordic-UART style:
//   RX (phone -> device, write / write-without-response): protocol lines, each
//      ending in '\n'. A line may be split over several writes.
//   TX (device -> phone, notify): the JSON messages, each ending in '\n',
//      split into MTU-sized notifications. The phone joins them back up.
//
// The app knows an LED Shooter by these UUIDs.
// Every phone gets its own client id, so games know who is who.
// NimBLE callbacks only queue events into Input; send()/loop() run in loop().
#pragma once
#include <Arduino.h>
#include <string>
#include "../core/Input.h"

#define PA_BLE_SERVICE "7a1e0001-5c3b-4d2a-9f6e-50a1c0de0002"
#define PA_BLE_RX "7a1e0002-5c3b-4d2a-9f6e-50a1c0de0002"
#define PA_BLE_TX "7a1e0003-5c3b-4d2a-9f6e-50a1c0de0002"

class BleLink {
 public:
  static constexpr uint32_t BLE_ID_BIT = 0x40000000;
  static constexpr int MAX_CONN = 3;  // CONFIG_BT_NIMBLE_MAX_CONNECTIONS on the C3 core

  void begin(const char *name, Input &in);
  void sendTo(uint32_t id, const char *text);
  void sendAll(const char *text);
  void loop();
  int count() const;

  // ---- called from the NimBLE host task (via the callback classes) ----
  void onConnect(uint16_t handle);
  void onDisconnect(uint16_t handle);
  void onSubscribe(uint16_t handle, bool on);
  void onWrite(uint16_t handle, const uint8_t *data, size_t len);

 private:
  struct Slot {
    volatile bool used = false;
    volatile bool subscribed = false;
    volatile uint16_t handle = 0;
    volatile uint32_t id = 0;
    // loop() task only
    uint32_t outId = 0;
    std::string out;
    // host task only
    char in[128];
    size_t inLen = 0;
  };
  Slot slots_[MAX_CONN];
  Input *in_ = nullptr;
  uint16_t txHandle_ = 0;
  uint32_t nextId_ = 1;
  portMUX_TYPE mux_ = portMUX_INITIALIZER_UNLOCKED;
  void *tx_ = nullptr;  // BLECharacteristic*

  Slot *find(uint16_t handle);
  void queue(Slot &s, const char *text);
};
