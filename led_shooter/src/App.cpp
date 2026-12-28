// LED Shooter by Junu, https://junu.store (Instagram: @junu.store)
// Required Notice: Copyright 2026 Junu (https://junu.store) and contributors
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Owns every subsystem; loop() is the only task that touches game/strip state.
#include "App.h"
#include <Arduino.h>
#include "esp_random.h"
#include "../config.h"
#include "core/Input.h"
#include "core/Origin.h"
#include "core/Settings.h"
#include "core/Sound.h"
#include "core/Strip.h"
#include "game/Animations.h"
#include "game/Effects.h"
#include "game/Music.h"
#include "game/Shooter.h"
#include "net/Phones.h"

namespace {
Strip strip;
Sound sound;
Settings settings;
Input input;
Phones phones;
Shooter game;
Effects fx;
Animations animations;
Music music;
uint32_t frame[MAX_LEDS];

bool cfgDirty = false, logSfx = false;

// The light switch. Off fades the strip to black; the mode keeps running
// underneath. Not saved: the strip always boots lit.
bool lightOn = true;
uint8_t fade = 255;
constexpr uint8_t FADE_STEP = 20;

// "Which one is it?" blink while pairing.
uint32_t helloAt = 0;
constexpr uint32_t HELLO_MS = 1500;

uint32_t lastFrame = 0, lastState = 0, lastStat = 0;
uint32_t frames = 0, maxLoopUs = 0;
char lastStateJson[256] = "";
const char *resetName = "";

void sfx(Sfx s) {
  sound.play(s);
  if (phones.count()) {
    char buf[40];
    snprintf(buf, sizeof buf, "{\"t\":\"sfx\",\"n\":\"%s\"}", sfxName(s));
    phones.sendAll(buf);
  }
  if (logSfx) Serial.printf("[sfx] %s\n", sfxName(s));
}

struct : ShooterListener {
  void onSfx(Sfx s) override { sfx(s); }
} gameSounds;

const char *resetReasonName(esp_reset_reason_t r) {
  switch (r) {
    case ESP_RST_POWERON: return "power-on";
    case ESP_RST_EXT: return "reset-pin";
    case ESP_RST_SW: return "software";
    case ESP_RST_PANIC: return "PANIC";
    case ESP_RST_INT_WDT:
    case ESP_RST_TASK_WDT:
    case ESP_RST_WDT: return "WATCHDOG";
    case ESP_RST_BROWNOUT: return "BROWNOUT";
    case ESP_RST_USB: return "usb";
    default: return "other";
  }
}

const char *blastName(Effects::Blast b) {
  switch (b) {
    case Effects::Blast::Charge: return "charge";
    case Effects::Blast::Fire: return "fire";
    case Effects::Blast::Impact: return "impact";
    default: return "idle";
  }
}

bool modeFromName(const char *name, Mode &out) {
  for (uint8_t i = 0; i < uint8_t(Mode::COUNT); i++)
    if (!strcmp(name, MODE_NAMES[i])) {
      out = Mode(i);
      return true;
    }
  return false;
}

uint32_t dimmed(uint32_t c, uint8_t k) {
  return ((((c >> 16) & 0xFF) * k / 255) << 16) | ((((c >> 8) & 0xFF) * k / 255) << 8) | ((c & 0xFF) * k / 255);
}

void switchMode(Mode m, uint32_t now) {
  if (m == settings.mode) {
    if (!lightOn) {  // asked for the mode it's already in, in the dark: light up
      lightOn = true;
      cfgDirty = true;
    }
    return;
  }
  if (settings.mode == Mode::Game) game.stop();
  settings.mode = m;
  if (m == Mode::Blast) fx.reset(now);
  if (m == Mode::Music) music.reset(now);
  sfx(Sfx::Select);
  lightOn = true;  // going somewhere new: you want to see it
  settings.markDirty(now);
  cfgDirty = true;
  lastStateJson[0] = 0;
  Serial.printf("[mode] %s\n", MODE_NAMES[uint8_t(m)]);
}

const char *phaseName(Shooter::Phase p) {
  switch (p) {
    case Shooter::Phase::Count: return "count";
    case Shooter::Phase::Play: return "play";
    case Shooter::Phase::Hurt: return "hurt";
    case Shooter::Phase::Over: return "over";
    default: return "idle";
  }
}

void applySettings() {
  strip.setBrightness(settings.bright);
  strip.setBudgetMa(POWER_PROFILE_MA[settings.power]);
  strip.setFlip(settings.flip);
  sound.setVolume(settings.vol);
  if (strip.length() != settings.leds) {
    strip.setLength(settings.leds);
    game.setLength(settings.leds);
  }
}

constexpr int CFG_MAX = 1100;

int cfgJson(char *buf, int n) {
  int k = snprintf(buf, n,
                   "{\"t\":\"cfg\",\"kind\":\"shooter\",\"fw\":\"" FW_VERSION "\",\"by\":\"" ORIGIN_BY "\",\"on\":%u,\"link\":\"ble\",\"wifi\":0,\"ssid\":\"%s\",\"buzzer\":\"%s\",\"budgetMa\":%u,\"reset\":\"%s\","
                   "\"powerNames\":[\"%s\",\"%s\",\"%s\"],\"minLeds\":%u,\"maxLeds\":%u,",
                   lightOn, phones.name(), sound.kindName(), strip.budgetMa(), resetName, POWER_PROFILE_NAME[0],
                   POWER_PROFILE_NAME[1], POWER_PROFILE_NAME[2], MIN_LEDS, MAX_LEDS);
  k += settings.toJson(buf + k, n - k);
  k += snprintf(buf + k, n - k, "}");
  return k;
}

void stateJson(char *buf, int n, uint32_t now) {
  snprintf(buf, n,
           "{\"t\":\"state\",\"mode\":\"%s\",\"phase\":\"%s\",\"n\":%u,\"score\":%lu,\"best\":%lu,\"level\":%u,"
           "\"pops\":%u,\"newBest\":%u,\"lives\":%u,\"blast\":\"%s\"}",
           MODE_NAMES[uint8_t(settings.mode)], phaseName(game.phase()), game.countLeft(now),
           (unsigned long)game.score(), (unsigned long)game.best(), game.level(), game.levelPops(), game.newBest(),
           game.lives(), blastName(fx.blastPhase()));
}

void sendCfg(uint32_t client) {
  char buf[CFG_MAX];
  cfgJson(buf, sizeof buf);
  if (client) phones.sendTo(client, buf);
  else Serial.printf("[cfg] %s\n", buf);
}

void printStat(uint32_t now) {
  Serial.printf("[stat] mode=%s phase=%s fps=%lu show=%luus maxloop=%luus est=%lumA cap=%u%% heap=%lu min=%lu clients=%d drop=%lu\n",
                MODE_NAMES[uint8_t(settings.mode)], phaseName(game.phase()), (unsigned long)(frames * 1000 / (now - lastStat + 1)),
                (unsigned long)strip.showUs, (unsigned long)maxLoopUs, (unsigned long)strip.estMa, strip.capPct,
                (unsigned long)ESP.getFreeHeap(), (unsigned long)ESP.getMinFreeHeap(), phones.count(),
                (unsigned long)input.dropped);
}

void handle(const Event &e, uint32_t now) {
  switch (e.type) {
    case Event::Mode: {
      Mode m;
      if (modeFromName(e.val, m)) switchMode(m, now);
      break;
    }
    case Event::Fire:
      if (settings.mode == Mode::Game) game.fire(e.color, now);
      break;
    case Event::NewGame:
      if (settings.mode == Mode::Game) {
        if (!lightOn) {
          lightOn = true;
          cfgDirty = true;
        }
        game.newGame(now);
      }
      break;
    case Event::EndGame:
      if (settings.mode == Mode::Game && game.phase() != Shooter::Phase::Idle) {
        game.stop();
        sfx(Sfx::Select);
      }
      break;
    case Event::Blast:
      if (settings.mode == Mode::Blast) fx.blast(now);
      break;
    case Event::Music:
      music.feed(reinterpret_cast<const uint8_t *>(e.val), e.color, now);
      break;
    case Event::Identify:
      helloAt = now ? now : 1;
      sfx(Sfx::Hello);
      break;
    case Event::Set: {
      if (!strcmp(e.key, "log")) {
        logSfx = e.val[0] == '1';
        break;
      }
      if (!strcmp(e.key, "on")) {  // the light switch (not a saved setting)
        bool want = e.val[0] == 't' ? !lightOn : e.val[0] != '0';
        if (want != lightOn) {
          lightOn = want;
          if (!want && game.running()) game.stop();  // nobody can play in the dark
          sfx(want ? Sfx::LightOn : Sfx::LightOff);
          Serial.printf("[light] %s\n", want ? "on" : "off");
        }
        cfgDirty = true;
        break;
      }
      if (!settings.apply(e.key, e.val)) {
        Serial.printf("[set] rejected %s=%s\n", e.key, e.val);
        cfgDirty = true;
        break;
      }
      if (!strcmp(e.key, "flip")) sfx(Sfx::Select);
      applySettings();
      if (!strcmp(e.key, "vol") && e.client) sound.play(Sfx::Connect);  // a sample for the phone's user, on the buzzer only: the phone would drown it
      settings.markDirty(now);
      cfgDirty = true;
      lastStateJson[0] = 0;  // the best score may have changed
      break;
    }
    case Event::Hello:
      sendCfg(e.client);
      lastStateJson[0] = 0;  // force a state send
      if (!e.client) printStat(now);
      break;
    case Event::Debug: {
      uint8_t c;
      int16_t pos;
      if (game.nearest(c, pos)) Serial.printf("[dbg] nearest %c %d %u\n", "RGB"[c], pos, unsigned(game.paceMs()));
      else Serial.printf("[dbg] nearest - -1 %u\n", unsigned(game.paceMs()));
      break;
    }
    case Event::Connect:
    case Event::Disconnect:
      if (e.type == Event::Connect) phones.add(e.client);
      else phones.remove(e.client);
      Serial.printf("[net] client %lu %s (%d connected)\n", (unsigned long)e.client,
                    e.type == Event::Connect ? "joined" : "left", phones.count());
      if (e.type == Event::Connect) {
        sendCfg(e.client);
        lastStateJson[0] = 0;
        sfx(Sfx::Connect);
      }
      break;
  }
}
}  // namespace

// ------------------------------------------------------------------ setup / loop

void appSetup() {
  // Room for log bursts, and never stall the game when USB is connected but
  // nobody is reading (e.g. powered from a laptop).
  Serial.setTxBufferSize(1024);
  Serial.setTxTimeoutMs(0);
  Serial.begin(115200);
  uint32_t t0 = millis();
  while (!Serial && millis() - t0 < 800) delay(10);
  resetName = resetReasonName(esp_reset_reason());
  Serial.printf("\n[boot] LED Shooter " FW_VERSION ", reset: %s\n", resetName);
  Serial.println("[boot] made by " ORIGIN_BY ", for personal use");
  if (esp_reset_reason() == ESP_RST_BROWNOUT)
    Serial.println("[boot] BROWNOUT: the supply sagged. Pick a lower brightness or a bigger supply.");

  settings.load();
  input.begin();
  strip.begin(settings.leds);
  sound.begin();
  game.begin(settings.leds, &settings.best, &gameSounds, esp_random());
  fx.begin(&gameSounds);
  fx.reset(millis());
  applySettings();
  phones.begin(input);
  sfx(Sfx::Boot);
  Serial.printf("[boot] ready: %s mode, %u LEDs, %s, LED budget %u mA, heap %lu\n", MODE_NAMES[uint8_t(settings.mode)],
                strip.length(), POWER_PROFILE_NAME[settings.power], strip.budgetMa(), (unsigned long)ESP.getFreeHeap());
  lastStat = millis();
}

void appLoop() {
  uint32_t loopStart = micros();
  uint32_t now = millis();
  input.pollSerial();
  Event e;
  for (int i = 0; i < 16 && input.pop(e); i++) handle(e, now);

  if (settings.mode == Mode::Game) game.update(now);
  else if (settings.mode == Mode::Blast) fx.update(now, strip.length(), settings.blastAuto && lightOn);
  if (game.takeBestChanged()) {
    settings.markDirty(now);
    cfgDirty = true;
  }

  if (now - lastFrame >= FRAME_MS) {
    lastFrame = now;
    // Anything that swaps the picture for another one: the strip starts its brightness afresh.
    uint32_t picture = uint32_t(settings.mode) | uint32_t(game.phase()) << 4 | uint32_t(settings.anim) << 8 | uint32_t(settings.palette) << 16 |
                       uint32_t(settings.musicStyle) << 24 | uint32_t(helloAt != 0) << 28;
    static uint32_t lastPicture = 0, lastColors = 0;
    uint32_t colors = settings.animColor ^ settings.solidColor * 3 ^ settings.blastColor * 5;
    if (picture != lastPicture || colors != lastColors) strip.newPicture();
    lastPicture = picture;
    lastColors = colors;
    switch (settings.mode) {
      case Mode::Game: game.draw(frame, now); break;
      case Mode::Anim:
        animations.draw(frame, strip.length(), settings.anim, settings.palette, screenToLed(settings.animColor), settings.animSpeed, now);
        break;
      case Mode::Solid: Effects::drawSolid(frame, strip.length(), screenToLed(settings.solidColor)); break;
      case Mode::Music:
        music.update(now);
        music.draw(frame, strip.length(), settings.musicStyle, now);
        break;
      default: fx.drawBlast(frame, strip.length(), screenToLed(settings.blastColor), now); break;
    }
    if (lightOn) fade = fade > 255 - FADE_STEP ? 255 : fade + FADE_STEP;
    else fade = fade < FADE_STEP ? 0 : fade - FADE_STEP;
    if (fade < 255)
      for (uint16_t i = 0; i < strip.length(); i++) frame[i] = dimmed(frame[i], fade);
    if (helloAt) {  // three cyan / pink blinks, even with the light off
      uint32_t t = now - helloAt;
      if (t >= HELLO_MS) helloAt = 0;
      else
        for (uint16_t i = 0; i < strip.length(); i++)
          frame[i] = t % 500 < 280 ? ((i / 5 + t / 500) % 2 ? 0xFF1EBE : 0x00DCFF) : 0;
    }
    strip.show(frame);
    frames++;
  }

  if (cfgDirty) {
    cfgDirty = false;
    char buf[CFG_MAX];
    cfgJson(buf, sizeof buf);
    phones.sendAll(buf);
  }
  if (now - lastState >= STATE_MIN_MS) {
    char buf[256];
    stateJson(buf, sizeof buf, now);
    if (strcmp(buf, lastStateJson)) {
      lastState = now;
      strcpy(lastStateJson, buf);
      phones.sendAll(buf);
      Serial.printf("[state] %s\n", buf);
    }
  }
  settings.saveIfDue(now);
  phones.loop();

  uint32_t us = micros() - loopStart;
  if (us > maxLoopUs) maxLoopUs = us;
  if (now - lastStat >= 30000) {
    printStat(now);
    lastStat = now;
    frames = 0;
    maxLoopUs = 0;
  }
  delay(1);  // yield to the Bluetooth task
}
