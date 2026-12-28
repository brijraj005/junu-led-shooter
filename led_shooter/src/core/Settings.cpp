// LED Shooter by Junu, https://junu.store (Instagram: @junu.store)
// Required Notice: Copyright 2026 Junu (https://junu.store) and contributors
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
#include "Settings.h"
#include <Preferences.h>
#include "../game/Animations.h"
#include "../game/Music.h"

namespace {
Preferences prefs;

long clampl(long v, long lo, long hi) { return v < lo ? lo : v > hi ? hi : v; }

bool parseColor(const char *val, uint32_t &out) {
  if (*val == '#') val++;
  char *end;
  unsigned long v = strtoul(val, &end, 16);
  if (end - val != 6 || !v) return false;  // black isn't a colour: the light would look broken. Off is the power button
  out = v & 0xFFFFFF;
  return true;
}
}  // namespace

const char *const MODE_NAMES[] = {"game", "anim", "solid", "blast", "music"};

void Settings::load() {
  prefs.begin("shooter", false);  // read-write so the namespace exists on first boot
  mode = Mode(clampl(prefs.getUChar("mode", uint8_t(mode)), 0, uint8_t(Mode::COUNT) - 1));
  bright = uint8_t(clampl(prefs.getUChar("level", bright), 5, 100));  // "bright" was before 3.0, on another scale
  power = uint8_t(clampl(prefs.getUChar("power", power), 0, POWER_PROFILES - 1));
  vol = prefs.getBool("sound", true) ? vol : 0;  // before the levels there was only on / off
  vol = uint8_t(clampl(prefs.getUChar("vol", vol), 0, BUZZER_LEVELS - 1));
  leds = uint16_t(clampl(prefs.getUShort("leds", leds), MIN_LEDS, MAX_LEDS));
  flip = prefs.getBool("flip", flip);
  best = prefs.getULong("best", 0);  // best0..2 were the three difficulties before 3.0, under other rules
  anim = uint8_t(clampl(prefs.getUChar("anim", anim), 0, Animations::KINDS - 1));
  palette = uint8_t(clampl(prefs.getUChar("palette", palette), 0, Animations::PALETTES - 1));
  auto color = [this](const char *key, uint32_t &c) {
    uint32_t v = prefs.getULong(key, c) & 0xFFFFFF;
    if (v) c = v;  // black could be saved before 3.1
  };
  color("brColor", animColor);  // "br": breathing was the first animation
  animSpeed = uint8_t(clampl(prefs.getUChar("brSpeed", animSpeed), 1, 10));
  color("soColor", solidColor);
  color("blColor", blastColor);
  blastAuto = prefs.getBool("blAuto", blastAuto);
  musicStyle = uint8_t(clampl(prefs.getUChar("muStyle", musicStyle), 0, Music::STYLES - 1));
  prefs.end();
}

void Settings::saveNow() {
  prefs.begin("shooter", false);
  prefs.putUChar("mode", uint8_t(mode));
  prefs.putUChar("level", bright);
  prefs.putUChar("power", power);
  prefs.putUChar("vol", vol);
  prefs.putUShort("leds", leds);
  prefs.putBool("flip", flip);
  prefs.putULong("best", best);
  prefs.putUChar("anim", anim);
  prefs.putUChar("palette", palette);
  prefs.putULong("brColor", animColor);
  prefs.putUChar("brSpeed", animSpeed);
  prefs.putULong("soColor", solidColor);
  prefs.putULong("blColor", blastColor);
  prefs.putBool("blAuto", blastAuto);
  prefs.putUChar("muStyle", musicStyle);
  prefs.end();
  dirty_ = false;
}

void Settings::saveIfDue(uint32_t now) {
  if (dirty_ && now - dirtyAt_ >= SETTINGS_SAVE_DELAY_MS) saveNow();
}

bool Settings::apply(const char *key, const char *val) {
  long v = strtol(val, nullptr, 10);
  if (!strcmp(key, "bright")) bright = uint8_t(clampl(v, 5, 100));
  else if (!strcmp(key, "power")) power = uint8_t(clampl(v, 0, POWER_PROFILES - 1));
  else if (!strcmp(key, "vol")) vol = uint8_t(clampl(v, 0, BUZZER_LEVELS - 1));
  else if (!strcmp(key, "leds")) leds = uint16_t(clampl(v, MIN_LEDS, MAX_LEDS));
  else if (!strcmp(key, "flip")) flip = v != 0;
  else if (!strcmp(key, "resetHi")) best = 0;
  else if (!strcmp(key, "anim")) anim = uint8_t(clampl(v, 0, Animations::KINDS - 1));
  else if (!strcmp(key, "palette")) palette = uint8_t(clampl(v, 0, Animations::PALETTES - 1));
  else if (!strcmp(key, "animColor")) return parseColor(val, animColor);
  else if (!strcmp(key, "animSpeed")) animSpeed = uint8_t(clampl(v, 1, 10));
  else if (!strcmp(key, "solidColor")) return parseColor(val, solidColor);
  else if (!strcmp(key, "blastColor")) return parseColor(val, blastColor);
  else if (!strcmp(key, "blastAuto")) blastAuto = v != 0;
  else if (!strcmp(key, "musicStyle")) musicStyle = uint8_t(clampl(v, 0, Music::STYLES - 1));
  else return false;
  return true;
}

int Settings::toJson(char *buf, int n) const {
  return snprintf(buf, n,
                  "\"mode\":\"%s\",\"bright\":%u,\"power\":%u,\"vol\":%u,\"leds\":%u,\"flip\":%u,"
                  "\"best\":%lu,\"anim\":%u,\"palette\":%u,\"animColor\":\"#%06lX\",\"animSpeed\":%u,"
                  "\"solidColor\":\"#%06lX\",\"blastColor\":\"#%06lX\",\"blastAuto\":%u,\"musicStyle\":%u",
                  MODE_NAMES[uint8_t(mode)], bright, power, vol, leds, flip,
                  (unsigned long)best, anim, palette, (unsigned long)animColor, animSpeed, (unsigned long)solidColor, (unsigned long)blastColor,
                  blastAuto, musicStyle);
}
