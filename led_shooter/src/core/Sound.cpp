// LED Shooter by Junu, https://junu.store (Instagram: @junu.store)
// Required Notice: Copyright 2026 Junu (https://junu.store) and contributors
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
#include "Sound.h"
#include <algorithm>
#include "driver/gpio.h"
#include "driver/ledc.h"
#include "esp_rom_gpio.h"
#include "soc/gpio_sig_map.h"
#include "../../config.h"

namespace {
constexpr ledc_mode_t MODE = LEDC_LOW_SPEED_MODE;
constexpr ledc_timer_t TIMER = LEDC_TIMER_0;
constexpr ledc_channel_t CH_A = LEDC_CHANNEL_0, CH_B = LEDC_CHANNEL_1;
constexpr ledc_timer_bit_t RES = LEDC_TIMER_13_BIT;  // 13 bits reaches down to ~10 Hz
constexpr uint32_t PERIOD = 1u << 13, HALF = PERIOD / 2;
constexpr uint16_t N = Sound::NATIVE;

using S = Sound::Step;
// Rhythm carries the effect on an active buzzer; on a passive one the pitches play
// too. Key moments use N, the active buzzer's own (loudest) tone.
const S FIRE_R[] = {{2000, 25}, {0, 0}};
const S FIRE_G[] = {{2400, 25}, {0, 0}};
const S FIRE_B[] = {{2800, 25}, {0, 0}};
const S HIT[] = {{900, 12}, {1700, 12}, {N, 45}, {0, 12}, {3000, 25}, {0, 0}};  // pop!
const S MISS[] = {{400, 30}, {300, 30}, {400, 30}, {300, 30}, {0, 0}};
const S SPEEDUP[] = {{1568, 45}, {2093, 45}, {N, 45}, {0, 30}, {N, 120}, {0, 0}};
const S DANGER[] = {{N, 6}, {0, 0}};
const S COUNT[] = {{N, 120}, {0, 0}};
const S GO[] = {{N, 350}, {0, 0}};
const S GAMEOVER[] = {{N, 160}, {0, 60}, {N, 160}, {0, 80}, {1047, 140}, {988, 140}, {932, 140}, {880, 500}, {0, 0}};
const S HIGHSCORE[] = {{N, 100}, {0, 40}, {N, 100}, {0, 40}, {2093, 100}, {2637, 100}, {3136, 100},
                       {0, 40}, {2637, 90}, {N, 400}, {0, 0}};
const S SELECT[] = {{2400, 40}, {0, 0}};
const S CONNECT[] = {{1568, 70}, {0, 30}, {N, 130}, {0, 0}};
const S BOOT[] = {{1047, 70}, {1319, 70}, {1568, 70}, {0, 40}, {N, 200}, {0, 0}};
// Energy blast: a rising charge whine, the shot, then the hit at the far end.
const S CHARGE[] = {{300, 90}, {420, 90}, {560, 90}, {740, 90}, {950, 90}, {1200, 90}, {1500, 90},
                    {1850, 90}, {2300, 90}, {2800, 90}, {0, 0}};
const S BLAST[] = {{N, 70}, {2200, 40}, {1700, 40}, {1300, 50}, {1000, 60}, {800, 80}, {0, 0}};
const S IMPACT[] = {{180, 60}, {120, 60}, {160, 60}, {90, 90}, {60, 140}, {0, 0}};
const S HURT[] = {{N, 140}, {0, 50}, {700, 90}, {500, 90}, {350, 180}, {0, 0}};
const S LIGHT_ON[] = {{1568, 30}, {0, 20}, {2349, 60}, {0, 0}};
const S LIGHT_OFF[] = {{2349, 30}, {0, 20}, {1568, 60}, {0, 0}};
const S HELLO[] = {{N, 90}, {0, 110}, {N, 90}, {0, 110}, {N, 160}, {0, 0}};

struct Entry {
  const S *seq;
  uint8_t prio;
};
// Order matches SFX_LIST in Sfx.h.
const Entry TABLE[] = {
    {FIRE_R, 1}, {FIRE_G, 1},   {FIRE_B, 1},    {HIT, 2},    {MISS, 2},    {SPEEDUP, 2}, {DANGER, 0},
    {COUNT, 3},  {GO, 3},       {GAMEOVER, 3},  {HIGHSCORE, 3}, {SELECT, 1}, {CONNECT, 2}, {BOOT, 3},
    {CHARGE, 2}, {BLAST, 3},    {IMPACT, 3},    {HURT, 3},   {LIGHT_ON, 2}, {LIGHT_OFF, 2}, {HELLO, 3},
};
static_assert(sizeof TABLE / sizeof TABLE[0] == size_t(Sfx::COUNT), "TABLE must match SFX_LIST");

// CPU cycles (160 = 1 us) until `sense`, discharged first, rises through its pull-up while the
// other leg is held LOW or HIGH. HELD = something keeps it down. Median of 5.
//   nothing between the legs: the other leg makes no difference
//   piezo: far slower (it's a capacitor); coil, or a diode the right way round: HELD
//   active buzzer: hardly conducts at this tiny current, but its + leg still rises a few us late
constexpr uint32_t HELD = UINT32_MAX;
constexpr uint32_t PIEZO_CYCLES = 25 * 160, LOADED_CYCLES = 200;

uint32_t riseCycles(uint8_t sense, uint8_t other, bool otherHigh) {
  uint32_t v[5];
  for (uint32_t &x : v) {
    pinMode(other, OUTPUT);
    digitalWrite(other, otherHigh);
    pinMode(sense, OUTPUT);
    digitalWrite(sense, LOW);
    delay(4);
    gpio_set_pull_mode(gpio_num_t(sense), GPIO_PULLUP_ONLY);
    noInterrupts();
    gpio_set_direction(gpio_num_t(sense), GPIO_MODE_INPUT);
    uint32_t t0 = ESP.getCycleCount(), t = 0;
    while (!gpio_get_level(gpio_num_t(sense)) && (t = ESP.getCycleCount() - t0) < 1600000) {}
    interrupts();
    x = t >= 1600000 ? HELD : t;
  }
  std::sort(v, v + 5);
  return v[2];
}
}  // namespace

const char *Sound::kindName() const {
  switch (kind_) {
    case Kind::Active: return "active";
    case Kind::Piezo: return "piezo";
    default: return "coil";
  }
}

void Sound::detect() {
  uint32_t a = riseCycles(PIN_BUZ_A, PIN_BUZ_B, false), a0 = riseCycles(PIN_BUZ_A, PIN_BUZ_B, true);
  uint32_t b = riseCycles(PIN_BUZ_B, PIN_BUZ_A, false), b0 = riseCycles(PIN_BUZ_B, PIN_BUZ_A, true);
  pinMode(PIN_BUZ_A, INPUT_PULLUP);
  pinMode(PIN_BUZ_B, INPUT_PULLUP);
  bool heldA = a == HELD, heldB = b == HELD;
  bool loadA = heldA || a > a0 + LOADED_CYCLES, loadB = heldB || b > b0 + LOADED_CYCLES;
  bool sure = true;
  if (heldA && heldB) {
    kind_ = Kind::Coil;
  } else if (!heldA && !heldB && (a > PIEZO_CYCLES || b > PIEZO_CYCLES)) {
    kind_ = Kind::Piezo;
  } else {
    // Current flows from the pulled-up leg into the LOW one: the loaded leg is +.
    kind_ = Kind::Active;
    sure = loadA != loadB || heldA != heldB;
    bool plusA = heldA != heldB ? heldA : loadA != loadB ? loadA : false;  // no clue: + on PIN_BUZ_B
    plus_ = plusA ? PIN_BUZ_A : PIN_BUZ_B;
    minus_ = plusA ? PIN_BUZ_B : PIN_BUZ_A;
  }
  Serial.printf("[sound] buzzer: %s%s, + on GPIO%d (rise in cycles, other leg low/high: GPIO%d %ld/%ld, GPIO%d %ld/%ld)\n",
                kindName(), sure ? "" : " (a guess: nothing measurable)", kind_ == Kind::Active ? plus_ : -1, PIN_BUZ_A, long(a),
                long(a0), PIN_BUZ_B, long(b), long(b0));
}

void Sound::attach() {
  ledc_timer_config_t t = {};
  t.speed_mode = MODE;
  t.duty_resolution = RES;
  t.timer_num = TIMER;
  t.freq_hz = 1000;
  t.clk_cfg = LEDC_USE_APB_CLK;
  ESP_ERROR_CHECK(ledc_timer_config(&t));

  ledc_channel_config_t c = {};
  c.speed_mode = MODE;
  c.timer_sel = TIMER;
  c.intr_type = LEDC_INTR_DISABLE;
  c.duty = 0;
  if (kind_ == Kind::Active) {
    // - terminal held LOW; GPIO9 stays driven, so pressing BOOT is harmless.
    pinMode(minus_, OUTPUT);
    digitalWrite(minus_, LOW);
    c.gpio_num = plus_;
    c.channel = CH_A;
    c.hpoint = 0;
    ESP_ERROR_CHECK(ledc_channel_config(&c));
    gpio_set_drive_capability(gpio_num_t(plus_), GPIO_DRIVE_CAP_3);
  } else {
    // Differential: two channels half a period apart, so the pins are always opposite.
    c.gpio_num = PIN_BUZ_A;
    c.channel = CH_A;
    c.hpoint = 0;
    ESP_ERROR_CHECK(ledc_channel_config(&c));
    c.gpio_num = PIN_BUZ_B;
    c.channel = CH_B;
    c.hpoint = HALF;
    ESP_ERROR_CHECK(ledc_channel_config(&c));
    gpio_drive_cap_t cap = kind_ == Kind::Coil ? GPIO_DRIVE_CAP_1 : GPIO_DRIVE_CAP_3;
    gpio_set_drive_capability(gpio_num_t(PIN_BUZ_A), cap);
    gpio_set_drive_capability(gpio_num_t(PIN_BUZ_B), cap);
  }
  // The same signal once more, for a buzzer behind a transistor.
  pinMode(PIN_BUZ_DRV, OUTPUT);
  esp_rom_gpio_connect_out_signal(PIN_BUZ_DRV, LEDC_LS_SIG_OUT0_IDX + CH_A, false, false);
  out(0);
}

void Sound::begin() {
  detect();
  attach();
  esp_timer_create_args_t args = {};
  args.callback = &Sound::onTimer;
  args.arg = this;
  args.dispatch_method = ESP_TIMER_TASK;
  args.name = "sfx";
  ESP_ERROR_CHECK(esp_timer_create(&args, &timer_));
}

void Sound::out(uint16_t hz) {
  bool active = kind_ == Kind::Active, full = vol_ >= BUZZER_LEVELS - 1;
  if (hz == 0) {
    ledc_stop(MODE, CH_A, 0);
    if (!active) ledc_stop(MODE, CH_B, 0);
    return;
  }
  if (hz == NATIVE) {
    if (active && full) {
      ledc_stop(MODE, CH_A, 1);  // steady DC: the buzzer's own tone, loudest
      return;
    }
    hz = 2700;
  }
  uint32_t width = PERIOD * BUZZER_WIDTH[vol_] / 100;
  ledc_set_freq(MODE, TIMER, hz);
  ledc_set_duty_with_hpoint(MODE, CH_A, width, 0);
  ledc_update_duty(MODE, CH_A);
  if (!active) {
    ledc_set_duty_with_hpoint(MODE, CH_B, width, HALF);
    ledc_update_duty(MODE, CH_B);
  }
}

// Runs in the esp_timer task (higher priority than loop() on this single core).
void Sound::advance() {
  const Step *seq = seq_;
  if (!seq) return;
  const Step &s = seq[idx_];
  if (s.ms == 0) {
    out(0);
    seq_ = nullptr;
    prio_ = 0;
    return;
  }
  out(s.hz);
  idx_ = idx_ + 1;
  esp_timer_start_once(timer_, uint64_t(s.ms) * 1000);
}

void Sound::play(Sfx s) {
  if (!vol_ || !timer_ || uint8_t(s) >= uint8_t(Sfx::COUNT)) return;
  const Entry &e = TABLE[uint8_t(s)];
  if (seq_ && e.prio < prio_) return;  // don't cut off something more important
  esp_timer_stop(timer_);
  seq_ = e.seq;
  idx_ = 0;
  prio_ = e.prio;
  advance();
}

void Sound::setVolume(uint8_t level) {
  vol_ = level < BUZZER_LEVELS ? level : BUZZER_LEVELS - 1;
  if (!vol_ && timer_) {
    esp_timer_stop(timer_);
    seq_ = nullptr;
    prio_ = 0;
    out(0);
  }
}
