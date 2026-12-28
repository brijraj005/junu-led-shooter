// LED Shooter by Junu, https://junu.store (Instagram: @junu.store)
// Required Notice: Copyright 2026 Junu (https://junu.store) and contributors
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Sound effect IDs. The game and the light effects emit these; the device buzzer and the phone both
// play them. The name is what goes to the phone ({"t":"sfx","n":"hit"}), so leave the
// names as they are: the Junu app knows them.
#pragma once
#include <stdint.h>

#define SFX_LIST(X)                                                                     \
  X(FireR, "fireR") X(FireG, "fireG") X(FireB, "fireB") X(Hit, "hit") X(Miss, "miss")   \
  X(SpeedUp, "speedup") X(Danger, "danger") X(Count, "count") X(Go, "go")               \
  X(GameOver, "gameover") X(HighScore, "highscore") X(Select, "select")                 \
  X(Connect, "connect") X(Boot, "boot") X(Charge, "charge") X(Blast, "blast")         \
  X(Impact, "impact") X(Hurt, "hurt") X(LightOn, "lighton") X(LightOff, "lightoff")     \
  X(Hello, "hello")

enum class Sfx : uint8_t {
#define SFX_ENUM(id, name) id,
  SFX_LIST(SFX_ENUM)
#undef SFX_ENUM
      COUNT
};

inline const char *sfxName(Sfx s) {
  static const char *const names[] = {
#define SFX_NAME(id, name) name,
      SFX_LIST(SFX_NAME)
#undef SFX_NAME
  };
  return uint8_t(s) < uint8_t(Sfx::COUNT) ? names[uint8_t(s)] : "?";
}
