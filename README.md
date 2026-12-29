# LED Shooter

Make your own LED game, by **Junu** ([junu.store](https://junu.store)). Coloured blocks march down an LED strip toward you, and you fire the matching colour from your phone. It is also a lamp with animations and music looks. No internet, no account.

**[Open the build book (PDF)](LED-Shooter-build-book.pdf)**: 12 pages with pictures of every step, from printing the case to making your own version of the game. The short version is below.

## Parts

- ESP32-C3 Super Mini, without header pins
- WS2812B LED strip, 5 V, 10 mm wide, 60 LEDs per metre, not waterproof (made for 75 LEDs, works with 10 to 300)
- Round buzzer, 12 mm wide and up to 10 mm high (optional)
- 4 screws, M2, 6 to 12 mm long
- Thin wire, a soldering iron, and a USB-C cable that carries data

## 1. Print the case

Everything is in [print](print/). With a Bambu Lab A1, open the `.3mf`: it has both parts and all settings (about 57 minutes, 16 g).

| File | Material |
|---|---|
| `body (black).stl`, front face down | Black PLA |
| `logo and ring (white).stl`, the first 3 layers of the body | White ABS |
| `back lid (black).stl`, flat side down | Black PLA |

For other printers: 0.2 mm layers, 3 walls, 25% infill, no supports.

**Want to change the case?** The CAD files are in [step](step/). STEP files open in FreeCAD, Fusion, SolidWorks and most other CAD programs. `full assembly with parts.step` also shows the board, buzzer, strip and screws in their places.

## 2. Connect the wires

| ESP32-C3 pin | Goes to |
|---|---|
| 5V | Strip 5V |
| G (GND) | Strip GND |
| 3 | Strip DIN, the end where the arrows on the strip point away from the board |
| 9 | Buzzer + |
| 8 | Buzzer − |

It starts with a limit that is safe for a USB port. Only choose a stronger supply in the app if you really use one. Connect its 5 V and ground straight to the strip, and leave the USB cable unplugged while you use it.

## 3. Put the code on it (before you close the case)

1. Green **Code** button, **Download ZIP**, then unzip it.
2. Install the [Arduino IDE](https://www.arduino.cc/en/software). In its Boards Manager, install **esp32 by Espressif Systems** (made with 3.3.12). No libraries needed.
3. Open `led_shooter/led_shooter.ino`.
4. Under **Tools** choose Board **ESP32C3 Dev Module**, USB CDC On Boot **Enabled**, Flash Mode **DIO**.
5. Pick the board's port and press Upload. If the port doesn't show up, hold BOOT while you plug the cable in. The strip then glows in rainbow colours.

## 4. Connect the Junu app

The app is for Android and is being tested on Google Play right now: message [@junu.store](https://www.instagram.com/junu.store/) on Instagram to get it. Tap **Add a device**, choose LED Shooter, and set the number of LEDs in Settings. The app itself is not part of this code.

## 5. Close the case

Press the buzzer into its ring with the pins facing you, lay the strip in the slot, and put the board in, USB end first. Tuck the wires in, then add the lid and the four screws.

## Make it your own

- Pins and power: `led_shooter/config.h`
- Speed and rules of the game: the numbers at the top of `led_shooter/src/game/Shooter.cpp`
- Animations: `led_shooter/src/game/Animations.cpp`

## For personal use

Copyright 2026 Junu ([junu.store](https://junu.store)) and contributors. Build it, change it and learn from it for yourself, for free. Don't sell the code, the case files (print and STEP), the build book, or lights made with them. If you pass it on, keep the credit to junu.store. The full terms: [PolyForm Noncommercial License 1.0.0](LICENSE) and [NOTICE](NOTICE).

Built one? Tag [@junu.store](https://www.instagram.com/junu.store/), we'd love to see it.
