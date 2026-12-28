// LED Shooter by Junu, https://junu.store (Instagram: @junu.store)
// Required Notice: Copyright 2026 Junu (https://junu.store) and contributors
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
/*
  LED Shooter: ESP32-C3 Super Mini + WS2812B strip + buzzer.
  Coloured blocks march toward you; fire the matching colour from the Junu app.

  Before you upload, choose under Tools: Board "ESP32C3 Dev Module",
  USB CDC On Boot "Enabled", Flash Mode "DIO". No libraries needed.

  Pins and power: config.h. What the app can ask for: src/core/Input.h.
*/
#if !ARDUINO_USB_CDC_ON_BOOT
#error "Choose Tools > USB CDC On Boot > Enabled, then upload again."
#endif

#include "src/App.h"

void setup() { appSetup(); }

void loop() { appLoop(); }
