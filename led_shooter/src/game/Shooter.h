// LED Shooter by Junu, https://junu.store (Instagram: @junu.store)
// Required Notice: Copyright 2026 Junu (https://junu.store) and contributors
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Game logic, pure C++ (no Arduino calls).
//
// Enemies march from the far end of the strip toward the player (position 0).
// One enemy is a block: a run of touching LEDs in one colour, never more than three,
// popped by one shot of that colour. A dark gap means the next block is another
// enemy, so it needs its own shot, even when it has the same colour.
//
// A wrong colour is not lost: it sticks to the front of the line as one more LED
// to clear (as in Zuma), one step closer to the player. Clearing it scores nothing.
//
// One endless game: every LEVEL_POPS enemies the level goes up and the march gets
// faster. Pace is set in human terms, the time between two enemies, not the time
// per LED, so it feels the same on any strip length. An enemy that reaches the
// player costs a life, clears the strip and eases the pace for a while.
#pragma once
#include <stdint.h>
#include "../../config.h"
#include "../core/Sfx.h"

class ShooterListener {
 public:
  virtual void onSfx(Sfx s) = 0;
  virtual ~ShooterListener() = default;
};

// Fixed-size FIFO. Enemies and shots each move in lockstep, so a FIFO keeps
// them sorted: the front enemy is the nearest, the front shot the farthest.
template <typename T, uint16_t N>
class Fifo {
 public:
  bool push(const T &v) {
    if (n_ == N) return false;
    buf_[(head_ + n_) % N] = v;
    n_++;
    return true;
  }
  void pop() {
    head_ = (head_ + 1) % N;
    n_--;
  }
  T &front() { return buf_[head_]; }
  const T &front() const { return buf_[head_]; }
  T &at(uint16_t i) { return buf_[(head_ + i) % N]; }
  const T &at(uint16_t i) const { return buf_[(head_ + i) % N]; }
  uint16_t size() const { return n_; }
  bool empty() const { return n_ == 0; }
  void clear() { head_ = n_ = 0; }
  bool pushFront(const T &v) {
    if (n_ == N) return false;
    head_ = uint16_t((head_ + N - 1) % N);
    buf_[head_] = v;
    n_++;
    return true;
  }

 private:
  T buf_[N];
  uint16_t head_ = 0, n_ = 0;
};

class Shooter {
 public:
  // Hurt: a block got through; the strip shows the lives left, then play goes on.
  enum class Phase : uint8_t { Idle, Count, Play, Hurt, Over };
  static constexpr uint8_t LIVES = 3, LEVEL_POPS = 10, MAX_BLOCK = 3;
  static constexpr uint32_t COUNT_BEAT_MS = 600, HURT_MS = 1500, POP_MS = 80;
  static constexpr uint32_t SHOT_CROSS_MS = 380;  // a shot crosses the whole strip in this time

  // best: the score the game updates on a new best (owned by Settings).
  void begin(uint16_t leds, uint32_t *best, ShooterListener *listener, uint32_t seed);
  void setLength(uint16_t leds);  // ends any game
  void stop();  // the player ends the game: the score still counts, back to the idle rainbow
  void newGame(uint32_t now);
  void fire(uint8_t color, uint32_t now);  // 0 red, 1 green, 2 blue
  void update(uint32_t now);
  // Logical frame, 0xRRGGBB per LED, px[0] = the player's end.
  void draw(uint32_t *px, uint32_t now) const;

  Phase phase() const { return phase_; }
  bool running() const { return phase_ == Phase::Count || phase_ == Phase::Play || phase_ == Phase::Hurt; }
  uint8_t countLeft(uint32_t now) const;  // 3, 2, 1 during the countdown
  uint32_t score() const { return score_; }
  uint32_t best() const { return best_ ? *best_ : 0; }
  uint8_t lives() const { return lives_; }
  uint16_t level() const { return uint16_t(score_ / LEVEL_POPS + 1); }
  uint8_t levelPops() const { return uint8_t(score_ % LEVEL_POPS); }  // toward the next level
  bool newBest() const { return newBest_; }
  bool takeBestChanged() {
    bool c = bestChanged_;
    bestChanged_ = false;
    return c;
  }
  uint16_t length() const { return leds_; }
  float paceMs() const;  // average time between two enemies right now
  uint16_t enemyCount() const { return enemies_.size(); }
  uint16_t shotsInFlight() const { return shots_.size(); }
  // Enemy i, counted from the player: its colour, nearest LED and length (stuck shots included).
  bool enemy(uint16_t i, uint8_t &color, float &pos, uint8_t &len) const;
  bool nearest(uint8_t &color, int16_t &pos) const;
  // The colour to fire next, once the shots already in the air have landed.
  bool nextTarget(uint8_t &color) const;

 private:
  struct Enemy {
    float at;  // reaches the player when march_ gets here
    uint8_t len, color;
    bool stuck;  // one of the player's own wrong shots
  };
  struct Shot {
    uint32_t born;
    uint8_t color;
  };
  struct Pop {  // a short white blink where a block was
    float pos;
    uint8_t len;
    uint32_t at;
    bool on;
  };

  float unit() const;  // strip length relative to 75 LEDs, for gaps and block sizes
  float rate() const;  // march speed, 1 = the start of the game
  float ledsPerMs() const;
  float shotPos(const Shot &s, uint32_t now) const;
  void spawn();
  void collide(uint32_t now);
  void onHit(const Enemy &e, uint32_t now);
  void onHurt(uint32_t now);
  void gameOver(uint32_t now);
  void keepBest();
  void sfx(Sfx s) {
    if (listener_) listener_->onSfx(s);
  }
  uint32_t nextRandom();
  uint8_t between(uint8_t lo, uint8_t hi) { return uint8_t(lo + nextRandom() % (hi - lo + 1)); }

  ShooterListener *listener_ = nullptr;
  uint32_t *best_ = nullptr;
  uint32_t rng_ = 1;
  uint16_t leds_ = DEFAULT_LEDS;

  Phase phase_ = Phase::Idle;
  uint8_t lives_ = LIVES;
  uint32_t score_ = 0;
  uint32_t easeFrom_ = 0;  // the score when a life was lost: the pace eases, then comes back
  bool eased_ = false;
  bool newBest_ = false, bestChanged_ = false;
  int lastBeat_ = -1;

  float march_ = 0, nextSpawn_ = 0;  // LEDs marched so far; where the next block enters
  uint8_t lastColor_ = 0, sameRun_ = 0;
  uint16_t spawned_ = 0;

  Fifo<Enemy, MAX_LEDS + 8> enemies_;
  Fifo<Shot, 8> shots_;
  Pop pops_[3] = {};

  uint32_t countStart_ = 0, lastUpdate_ = 0, hurtAt_ = 0, overAt_ = 0, nextDanger_ = 0;
  uint32_t cannonFlashUntil_ = 0;
  uint8_t cannonColor_ = 0;
};
