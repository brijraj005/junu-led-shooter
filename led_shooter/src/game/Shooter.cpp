// LED Shooter by Junu, https://junu.store (Instagram: @junu.store)
// Required Notice: Copyright 2026 Junu (https://junu.store) and contributors
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
#include "Shooter.h"
#include <math.h>

namespace {
// The time between two enemies on level 1. For scale: picking one of three colours
// and pressing it takes most people 0.5 to 0.8 s when the targets keep coming, good
// players about 0.4 s. Each level adds LEVEL_UP to the speed.
constexpr float PACE_MS = 1700, LEVEL_UP = 0.16f;
constexpr float EASE = 0.75f;         // the pace right after losing a life...
constexpr uint8_t EASE_POPS = 10;     // ...back to normal over this many pops
constexpr uint8_t LEN_MIN = 2;        // a block is 2 or 3 LEDs: a single one is your own stuck shot
constexpr uint8_t GAP_MIN = 4, GAP_MAX = 8;  // dark LEDs between two blocks, on a 75 LED strip
constexpr uint8_t TWIN_PCT = 18;      // chance of a same-colour block right behind: two quick shots
constexpr float SPACING = (LEN_MIN + Shooter::MAX_BLOCK + GAP_MIN + GAP_MAX) * 0.5f;

const uint32_t PALETTE[3] = {0xFF0000, 0x00FF00, 0x0000FF};
const Sfx FIRE_SFX[3] = {Sfx::FireR, Sfx::FireG, Sfx::FireB};

constexpr uint8_t TWIN_GAP = 2;
constexpr float LEVEL_REST = 1.2f;  // a breather between levels, in extra average spacings
constexpr uint32_t DANGER_MS = 1500;    // warn when a block is this close to getting through
constexpr uint32_t DANGER_TICK_MS = 240;

bool reached(uint32_t now, uint32_t t) { return int32_t(now - t) >= 0; }

uint32_t scalef(uint32_t c, float f) {
  if (f <= 0) return 0;
  if (f > 1) f = 1;
  uint32_t k = uint32_t(f * 256);
  return ((((c >> 16) & 0xFF) * k >> 8) << 16) | ((((c >> 8) & 0xFF) * k >> 8) << 8) | ((c & 0xFF) * k >> 8);
}

uint32_t brighter(uint32_t a, uint32_t b) {  // per channel max
  uint32_t out = 0;
  for (int sh = 0; sh <= 16; sh += 8) {
    uint32_t x = (a >> sh) & 0xFF, y = (b >> sh) & 0xFF;
    out |= (x > y ? x : y) << sh;
  }
  return out;
}

// h 0..1535 (six 256-step sectors), v 0..1
uint32_t hue(uint16_t h, float v) {
  h %= 1536;
  uint8_t f = h & 0xFF;
  uint32_t r, g, b;
  switch (h >> 8) {
    case 0: r = 255, g = f, b = 0; break;
    case 1: r = 255 - f, g = 255, b = 0; break;
    case 2: r = 0, g = 255, b = f; break;
    case 3: r = 0, g = 255 - f, b = 255; break;
    case 4: r = f, g = 0, b = 255; break;
    default: r = 255, g = 0, b = 255 - f; break;
  }
  return scalef((r << 16) | (g << 8) | b, v);
}
}  // namespace

// ------------------------------------------------------------ set-up

void Shooter::begin(uint16_t leds, uint32_t *best, ShooterListener *listener, uint32_t seed) {
  best_ = best;
  listener_ = listener;
  rng_ = seed ? seed : 1;
  setLength(leds);
}

uint32_t Shooter::nextRandom() {  // xorshift32
  rng_ ^= rng_ << 13;
  rng_ ^= rng_ >> 17;
  rng_ ^= rng_ << 5;
  return rng_ >> 4;  // the low bits are the weakest
}

void Shooter::setLength(uint16_t leds) {
  leds_ = leds < MIN_LEDS ? MIN_LEDS : leds > MAX_LEDS ? MAX_LEDS : leds;
  enemies_.clear();
  shots_.clear();
  phase_ = Phase::Idle;
}

void Shooter::stop() {
  if (running()) keepBest();
  setLength(leds_);
}

void Shooter::newGame(uint32_t now) {
  enemies_.clear();
  shots_.clear();
  for (auto &p : pops_) p.on = false;
  score_ = 0;
  eased_ = false;
  lives_ = LIVES;
  newBest_ = false;
  countStart_ = now;
  lastBeat_ = -1;
  phase_ = Phase::Count;
}

uint8_t Shooter::countLeft(uint32_t now) const {
  if (phase_ != Phase::Count) return 0;
  int left = 3 - int((now - countStart_) / COUNT_BEAT_MS);
  return left > 0 ? uint8_t(left) : 0;
}

// ------------------------------------------------------------ pace

float Shooter::unit() const {
  float u = leds_ / 75.0f;
  return u < 0.5f ? 0.5f : u;
}

float Shooter::rate() const {
  float r = 1 + LEVEL_UP * (level() - 1);
  if (eased_ && score_ - easeFrom_ < EASE_POPS) r *= EASE + (1 - EASE) * (score_ - easeFrom_) / EASE_POPS;
  return r;
}

float Shooter::paceMs() const { return PACE_MS / rate(); }

float Shooter::ledsPerMs() const {
  // Block sizes don't grow with the strip, the gaps do.
  float spacing = (LEN_MIN + MAX_BLOCK) * 0.5f + (GAP_MIN + GAP_MAX) * 0.5f * unit();
  return spacing / paceMs();
}

float Shooter::shotPos(const Shot &s, uint32_t now) const {
  float perMs = leds_ / float(SHOT_CROSS_MS);
  return (now - s.born) * (perMs < 0.1f ? 0.1f : perMs);
}

// ------------------------------------------------------------ play

void Shooter::fire(uint8_t color, uint32_t now) {
  if (phase_ != Phase::Play || color > 2) return;
  if (!shots_.push({now, color})) return;  // 8 already in flight
  cannonColor_ = color;
  cannonFlashUntil_ = now + 90;
  sfx(FIRE_SFX[color]);
}

bool Shooter::enemy(uint16_t i, uint8_t &color, float &pos, uint8_t &len) const {
  if (i >= enemies_.size()) return false;
  const Enemy &e = enemies_.at(i);
  color = e.color;
  pos = e.at - march_;
  len = e.len;
  return true;
}

bool Shooter::nearest(uint8_t &color, int16_t &pos) const {
  uint8_t len;
  float p;
  if (phase_ != Phase::Play || !enemy(0, color, p, len) || p >= leds_) return false;
  pos = int16_t(p);
  return true;
}

bool Shooter::nextTarget(uint8_t &color) const {
  if (phase_ != Phase::Play) return false;
  uint8_t stuck[8], n = 0;  // wrong shots still in the air will stick in front
  uint16_t e = 0;
  for (uint16_t i = 0; i < shots_.size(); i++) {
    uint8_t c = shots_.at(i).color;
    if (n && stuck[n - 1] == c) n--;
    else if (!n && e < enemies_.size() && enemies_.at(e).color == c) e++;
    else stuck[n++] = c;
  }
  if (n) {
    color = stuck[n - 1];
    return true;
  }
  if (e >= enemies_.size() || enemies_.at(e).at - march_ > leds_ - 1) return false;
  color = enemies_.at(e).color;
  return true;
}

// Queue the block that enters at nextSpawn_ and decide where the one after it goes.
void Shooter::spawn() {
  bool twin = spawned_ > 2 && sameRun_ == 0 && nextRandom() % 100 < TWIN_PCT;
  uint8_t color = twin ? lastColor_ : uint8_t(nextRandom() % 3);
  if (!twin && color == lastColor_ && sameRun_ >= 1) color = uint8_t((color + 1 + nextRandom() % 2) % 3);
  sameRun_ = spawned_ && color == lastColor_ ? sameRun_ + 1 : 0;
  lastColor_ = color;

  float u = unit();
  uint8_t len = leds_ < 30 ? 1 : between(LEN_MIN, MAX_BLOCK);
  if (twin) {  // tuck it in right behind the last block, keeping a clear gap
    float tuck = nextSpawn_ - (enemies_.empty() ? nextSpawn_ : enemies_.at(enemies_.size() - 1).at +
                                                                   enemies_.at(enemies_.size() - 1).len + TWIN_GAP * u);
    if (tuck > 0 && nextSpawn_ - tuck >= march_ + leds_ - 1) nextSpawn_ -= tuck;
  }
  enemies_.push({nextSpawn_, len, color, false});
  spawned_++;

  float gap = between(GAP_MIN, GAP_MAX) * u;
  if (gap < 2) gap = 2;
  nextSpawn_ += len + gap;
  if (spawned_ % LEVEL_POPS == 0) nextSpawn_ += SPACING * u * LEVEL_REST;
}

void Shooter::update(uint32_t now) {
  if (phase_ == Phase::Count) {
    int beat = int((now - countStart_) / COUNT_BEAT_MS);
    if (beat == lastBeat_) return;
    lastBeat_ = beat;
    if (beat < 3) {
      sfx(Sfx::Count);
      return;
    }
    sfx(Sfx::Go);
    march_ = 0;
    nextSpawn_ = leds_ - 1;  // the first block is on the strip straight away
    spawned_ = 0;
    sameRun_ = 0;
    lastUpdate_ = nextDanger_ = now;
    phase_ = Phase::Play;
  }
  if (phase_ == Phase::Hurt && reached(now, hurtAt_ + HURT_MS)) {
    phase_ = Phase::Play;
    lastUpdate_ = now;
  }
  if (phase_ != Phase::Play) return;

  uint32_t dt = now - lastUpdate_;
  if (dt > 100) dt = 100;  // a stalled loop must not teleport the enemies
  lastUpdate_ = now;
  march_ += dt * ledsPerMs();
  if (march_ > 4096) {  // keep the floats small enough to stay precise
    for (uint16_t i = 0; i < enemies_.size(); i++) enemies_.at(i).at -= 4096;
    nextSpawn_ -= 4096;
    march_ -= 4096;
  }
  // Blocks are queued one ahead, just out of sight, so a twin can be tucked in.
  while (nextSpawn_ - march_ < leds_ + 12 * unit() && enemies_.size() < MAX_LEDS / 2) spawn();

  collide(now);
  if (phase_ != Phase::Play || enemies_.empty()) return;

  float near = enemies_.front().at - march_;
  if (near <= 0) {
    onHurt(now);
  } else if (near <= DANGER_MS * ledsPerMs() && reached(now, nextDanger_)) {
    nextDanger_ = now + DANGER_TICK_MS;
    sfx(Sfx::Danger);
  }
}

// Only the farthest shot and the nearest block can meet. ">=" rather than "=="
// so a shot never skips past a block that moved toward it.
void Shooter::collide(uint32_t now) {
  while (!shots_.empty()) {
    float p = shotPos(shots_.front(), now);
    if (!enemies_.empty() && p >= enemies_.front().at - march_ && enemies_.front().at - march_ < leds_) {
      Enemy e = enemies_.front();
      uint8_t color = shots_.front().color;
      shots_.pop();
      if (color == e.color) {
        enemies_.pop();
        onHit(e, now);
      } else {
        enemies_.pushFront({e.at - 1, 1, color, true});  // it joins the line, one step closer to you
        sfx(Sfx::Miss);
      }
    } else if (p >= leds_) {
      shots_.pop();  // flew off the far end
    } else {
      break;
    }
  }
}

void Shooter::onHit(const Enemy &e, uint32_t now) {
  Pop *slot = &pops_[0];
  for (auto &p : pops_) {  // a free one, else the oldest
    if (!p.on || now - p.at >= POP_MS) {
      slot = &p;
      break;
    }
    if (int32_t(p.at - slot->at) < 0) slot = &p;
  }
  *slot = {e.at - march_, e.len, now, true};
  if (!e.stuck) score_++;
  sfx(!e.stuck && score_ % LEVEL_POPS == 0 ? Sfx::SpeedUp : Sfx::Hit);  // SpeedUp: the next level
}

void Shooter::onHurt(uint32_t now) {
  lives_--;
  shots_.clear();
  if (!lives_) {
    gameOver(now);
    return;
  }
  // Everything on the strip goes, so the player gets a fresh start at an easier
  // pace instead of losing the other lives in a row.
  enemies_.clear();
  nextSpawn_ = march_ + leds_ - 1;
  sameRun_ = 0;
  easeFrom_ = score_;
  eased_ = true;
  hurtAt_ = now;
  phase_ = Phase::Hurt;
  sfx(Sfx::Hurt);
}

void Shooter::keepBest() {
  newBest_ = best_ && score_ > *best_;
  if (newBest_) {
    *best_ = score_;
    bestChanged_ = true;
  }
}

void Shooter::gameOver(uint32_t now) {
  phase_ = Phase::Over;
  overAt_ = now;
  keepBest();
  sfx(newBest_ ? Sfx::HighScore : Sfx::GameOver);
}

// ------------------------------------------------------------ rendering

void Shooter::draw(uint32_t *px, uint32_t now) const {
  for (uint16_t i = 0; i < leds_; i++) px[i] = 0;
  auto set = [&](int pos, uint32_t c) {
    if (pos >= 0 && pos < leds_) px[pos] = c;
  };
  auto glow = [&](int pos, uint32_t c) {
    if (pos >= 0 && pos < leds_) px[pos] = brighter(px[pos], c);
  };

  switch (phase_) {
    case Phase::Idle: {  // breathing rainbow
      float v = 0.24f + 0.76f * (0.5f + 0.5f * sinf(now / 600.0f));
      for (uint16_t i = 0; i < leds_; i++) set(i, hue(uint16_t(now / 4 + i * 1536u / leds_), v));
      break;
    }

    case Phase::Count: {  // 3, 2, 1 thirds of the strip
      int len = leds_ * countLeft(now) / 3;
      float beat = 1 - float((now - countStart_) % COUNT_BEAT_MS) / COUNT_BEAT_MS;
      for (int i = 0; i < len; i++) set(i, scalef(0xFFFFFF, 0.08f + 0.25f * beat * beat));
      break;
    }

    case Phase::Play: {
      // Effects stay small: what comes next must always be visible.
      for (const Pop &p : pops_) {  // a white blink on the block's own LEDs, a dim one beside it
        if (!p.on || now - p.at >= POP_MS) continue;
        int a = int(p.pos + 0.5f);
        glow(a - 1, 0x404040);
        for (int k = 0; k < p.len; k++) glow(a + k, 0xFFFFFF);
        glow(a + p.len, 0x404040);
      }
      for (uint16_t i = 0; i < shots_.size(); i++) {  // a dot with a dim tail
        const Shot &s = shots_.at(i);
        int head = int(shotPos(s, now));
        if (head > 1) glow(head - 1, scalef(PALETTE[s.color], 0.17f));
        glow(head, PALETTE[s.color]);
      }
      // Blocks go on top, so an effect never hides or recolours a target. Their
      // edges fade across two LEDs as they move: slow marches glide, not hop.
      for (uint16_t i = 0; i < enemies_.size(); i++) {
        const Enemy &e = enemies_.at(i);
        float a = e.at - march_, b = a + e.len;
        if (a >= leds_) break;
        for (int k = int(floorf(a)); k < b; k++) {
          float cover = (b < k + 1 ? b : k + 1) - (a > k ? a : k);
          if (cover > 0.04f) set(k, scalef(PALETTE[e.color], cover * cover));
        }
      }
      bool danger = !enemies_.empty() && enemies_.front().at - march_ <= DANGER_MS * ledsPerMs();
      uint32_t cannon = 0x101010;
      if (!reached(now, cannonFlashUntil_)) cannon = PALETTE[cannonColor_];
      else if (danger && (now / 125) % 2) cannon = 0x600000;
      set(0, cannon);
      break;
    }

    case Phase::Hurt: {  // red shockwave from the player's end, then the lives left as white blocks
      uint32_t t = now - hurtAt_;
      float front = t * leds_ / 350.0f;
      for (uint16_t i = 0; i < leds_ && t < 700; i++) {
        float d = front - i;
        if (d >= 0) glow(i, scalef(0xFF0000, (1 - d / (leds_ * 0.5f)) * (1 - t / 700.0f)));
      }
      if (t >= 500) {
        int size = int(3 * unit() + 0.5f), gap = size;
        if (size < 1) size = gap = 1;
        float v = t < 700 ? (t - 500) / 200.0f : t > HURT_MS - 250 ? (HURT_MS - t) / 250.0f : 1;
        for (int l = 0; l < lives_; l++)
          for (int k = 0; k < size; k++) glow(l * (size + gap) + k, scalef(0xFFFFFF, 0.5f * v));
      }
      break;
    }

    case Phase::Over: {  // three red flashes, then dim red
      uint32_t t = now - overAt_;
      uint32_t c = t < 900 ? ((t / 150) % 2 ? 0 : 0xFF0000) : 0x200000;
      for (uint16_t i = 0; i < leds_; i++) set(i, c);
      break;
    }
  }
}
