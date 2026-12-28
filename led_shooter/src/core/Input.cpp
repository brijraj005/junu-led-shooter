// LED Shooter by Junu, https://junu.store (Instagram: @junu.store)
// Required Notice: Copyright 2026 Junu (https://junu.store) and contributors
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
#include "Input.h"

void Input::begin() { q_ = xQueueCreate(32, sizeof(Event)); }

bool Input::push(const Event &e) {
  if (xQueueSend(q_, &e, 0) == pdTRUE) return true;
  dropped++;
  return false;
}

void Input::pushConnect(uint32_t client, bool connected) {
  Event e = {};
  e.type = connected ? Event::Connect : Event::Disconnect;
  e.client = client;
  push(e);
}

static const char *skipSpaces(const char *p) {
  while (*p == ' ') p++;
  return p;
}

// Copy one space-delimited word; returns the position after it.
static const char *word(const char *p, char *out, size_t n) {
  p = skipSpaces(p);
  size_t i = 0;
  while (*p && *p != ' ') {
    if (i + 1 < n) out[i++] = *p;
    p++;
  }
  out[i] = 0;
  return p;
}

static int hexDigit(char c) {
  if (c >= '0' && c <= '9') return c - '0';
  if (c >= 'a' && c <= 'f') return c - 'a' + 10;
  if (c >= 'A' && c <= 'F') return c - 'A' + 10;
  return -1;
}

bool Input::pushLine(const char *line, size_t len, uint32_t client) {
  char buf[96];
  if (len >= sizeof buf) len = sizeof buf - 1;
  memcpy(buf, line, len);
  buf[len] = 0;
  while (len && (buf[len - 1] == '\r' || buf[len - 1] == '\n' || buf[len - 1] == ' ')) buf[--len] = 0;
  const char *p = skipSpaces(buf);
  if (!*p) return false;

  Event e = {};
  e.client = client;
  char cmd = *p++;
  switch (cmd) {
    case 'f': {
      char c[4];
      word(p, c, sizeof c);
      const char *colors = "RGB";
      const char *hit = c[0] ? strchr(colors, toupper(c[0])) : nullptr;
      if (!hit) return false;
      e.type = Event::Fire;
      e.color = uint8_t(hit - colors);
      break;
    }
    case 'm':
      e.type = Event::Mode;
      word(p, e.val, sizeof e.val);
      if (!e.val[0]) return false;
      break;
    case 'v': {
      p = skipSpaces(p);
      for (int i = 0; i < 8; i++) {
        int hi = hexDigit(p[0]), lo = hi < 0 ? -1 : hexDigit(p[1]);
        if (lo < 0) return false;
        e.val[i] = char(hi << 4 | lo);
        p += 2;
      }
      e.color = *p == '1';
      e.type = Event::Music;
      break;
    }
    case 'i': e.type = Event::Identify; break;
    case 'n': e.type = Event::NewGame; break;
    case 'q': e.type = Event::EndGame; break;
    case 'x': e.type = Event::Blast; break;
    case 's':
      e.type = Event::Set;
      p = word(p, e.key, sizeof e.key);
      if (*p == ' ') p++;
      strlcpy(e.val, p, sizeof e.val);  // rest of the line
      if (!e.key[0]) return false;
      break;
    case '?': e.type = Event::Hello; break;
    case 'd': e.type = Event::Debug; break;
    default: return false;
  }
  return push(e);
}

void Input::pollSerial() {
  while (Serial.available()) {
    char c = char(Serial.read());
    if (c == '\n' || c == '\r') {
      if (serialLen_) pushLine(serialBuf_, serialLen_, 0);
      serialLen_ = 0;
    } else if (serialLen_ + 1 < sizeof serialBuf_) {
      serialBuf_[serialLen_++] = c;
    }
  }
}
