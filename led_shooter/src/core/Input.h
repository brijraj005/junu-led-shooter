// LED Shooter by Junu, https://junu.store (Instagram: @junu.store)
// Required Notice: Copyright 2026 Junu (https://junu.store) and contributors
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Thread-safe event queue. Bluetooth writes
// (NimBLE host task) and the serial reader parse the same text protocol into Events; loop() drains them, so all
// game/strip state is touched from one task only.
//
// Phone -> device text protocol (one command per message / serial line):
//   m <mode>           switch mode: game anim solid blast music
//   f <R|G|B>          game: fire a red / green / blue shot
//   n                  game: new game (start or restart)
//   q                  game: end it now, or clear GAME OVER off the strip
//   x                  blast: fire an energy blast
//   s <key> <value>    change a setting (bright power vol leds flip resetHi anim palette
//                      animColor animSpeed solidColor blastColor blastAuto musicStyle; log for serial;
//                      on 0|1|t = lights off / on / toggle)
//   v <16 hex><0|1>    music: eight loudness bands (2 hex digits each, bass first) + beat mark
//   i                  identify: blink and beep, so you know which device you're pairing
//   ?                  ask for cfg + state
//   d                  debug: print the nearest enemy
#pragma once
#include <Arduino.h>
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"

struct Event {
  enum Type : uint8_t { Mode, Fire, NewGame, EndGame, Blast, Music, Identify, Set, Hello, Debug, Connect, Disconnect } type;
  uint8_t color;    // Fire: 0 red, 1 green, 2 blue; Music: 1 = beat
  uint32_t client;  // 0 = serial
  char key[16];
  char val[40];     // Music: the eight bands as raw bytes
};

class Input {
 public:
  void begin();
  bool push(const Event &e);
  bool pop(Event &e) { return xQueueReceive(q_, &e, 0) == pdTRUE; }
  // Parse one protocol line and queue it. Safe from any task.
  bool pushLine(const char *line, size_t len, uint32_t client);
  void pushConnect(uint32_t client, bool connected);
  // Feed serial bytes; complete lines are queued as client 0.
  void pollSerial();
  uint32_t dropped = 0;

 private:
  QueueHandle_t q_ = nullptr;
  char serialBuf_[96];
  size_t serialLen_ = 0;
};
