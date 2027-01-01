#pragma once
// Donanımdan bağımsız kısım: UTF-8 metin -> piksel sütunları, kaydırma ve
// modül yerleşimi. Bilgisayarda test edilebilir (bkz. test/test_text.cpp).
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <stdio.h>
#include <string>
#include <vector>
#include "font.h"

static const int MODULES = 4;
static const int WIDTH = MODULES * 8;

enum Mode : uint8_t { MODE_LEFT = 0, MODE_RIGHT = 1, MODE_STATIC = 2 };

// Sıradaki karakteri okur, i'yi ilerletir. Bozuk dizide '?' döner.
inline uint32_t nextCodepoint(const std::string &s, size_t &i) {
  uint8_t b = s[i++];
  if (b < 0x80) return b;
  int extra = (b & 0xE0) == 0xC0 ? 1 : (b & 0xF0) == 0xE0 ? 2 : (b & 0xF8) == 0xF0 ? 3 : 0;
  if (!extra) return '?';
  uint32_t cp = b & (0x3F >> extra);
  while (extra--) {
    if (i >= s.size() || ((uint8_t)s[i] & 0xC0) != 0x80) return '?';
    cp = (cp << 6) | ((uint8_t)s[i++] & 0x3F);
  }
  return cp;
}

inline const uint8_t *glyphFor(uint32_t cp) {
  switch (cp) { // telefon klavyelerinin "akıllı" işaretleri
    case 0x2018: case 0x2019: cp = '\''; break;
    case 0x201C: case 0x201D: cp = '"'; break;
    case 0x2013: case 0x2014: cp = '-'; break;
    case 0x2764: cp = 0x2665; break;
    case 0x00A0: case '\n': case '\t': cp = ' '; break;
  }
  if (cp >= 32 && cp < 127) return FONT_ASCII[cp - 32];
  for (const ExtraGlyph &g : FONT_EXTRA)
    if (g.code == cp) return g.cols;
  return FONT_ASCII['?' - 32];
}

inline std::vector<uint8_t> renderText(const std::string &s) {
  std::vector<uint8_t> out;
  out.reserve(s.size() * 6);
  for (size_t i = 0; i < s.size();) {
    uint32_t cp = nextCodepoint(s, i);
    if (cp == 0xFE0F || cp == '\r') continue; // emoji biçim seçici
    const uint8_t *g = glyphFor(cp);
    int a = 0, b = 4;
    while (a <= b && !g[a]) a++;
    while (b > a && !g[b]) b--;
    if (a > b) { // boşluk
      out.insert(out.end(), 3, 0);
      continue;
    }
    out.insert(out.end(), g + a, g + b + 1);
    out.push_back(0);
  }
  while (!out.empty() && !out.back()) out.pop_back();
  return out;
}

struct Scroller {
  std::vector<uint8_t> strip;
  Mode mode = MODE_LEFT;
  int x = WIDTH; // metnin sol kenarının ekrandaki yeri

  // Sığmayan sabit yazı okunabilsin diye sola kayar.
  Mode effectiveMode() const {
    return mode == MODE_STATIC && (int)strip.size() > WIDTH ? MODE_LEFT : mode;
  }

  void reset() {
    int w = strip.size();
    Mode m = effectiveMode();
    x = m == MODE_LEFT ? WIDTH : m == MODE_RIGHT ? -w : (WIDTH - w) / 2;
  }

  // Bir piksel ilerler; metin ekrandan tamamen çıkınca başa döner ve true verir.
  bool advance() {
    int w = strip.size();
    Mode m = effectiveMode();
    if (m == MODE_STATIC) return false;
    x += m == MODE_LEFT ? -1 : 1;
    if (m == MODE_LEFT ? x > -w : x < WIDTH) return false;
    reset();
    return true;
  }

  void frame(uint8_t cols[WIDTH]) const {
    for (int i = 0; i < WIDTH; i++) {
      int s = i - x;
      cols[i] = s >= 0 && s < (int)strip.size() ? strip[s] : 0;
    }
  }
};

// Ekran sütunlarını MAX7219 satır baytlarına çevirir. out[satır][0] zincire ilk
// gönderilen, yani DIN girişine en uzak modüldür.
// rotation: her modülün içindeki 90 derecelik dönüş (0-3).
inline void mapRows(const uint8_t cols[WIDTH], uint8_t rotation, bool reversed,
                    uint8_t out[8][MODULES]) {
  memset(out, 0, 8 * MODULES);
  for (int cx = 0; cx < WIDTH; cx++) {
    int m = cx / 8, px = cx % 8;
    int slot = reversed ? MODULES - 1 - m : m;
    for (int y = 0; y < 8; y++) {
      if (!(cols[cx] >> y & 1)) continue;
      int rx = px, ry = y;
      switch (rotation & 3) {
        case 1: rx = 7 - y; ry = px; break;
        case 2: rx = 7 - px; ry = 7 - y; break;
        case 3: rx = y; ry = 7 - px; break;
      }
      out[ry][slot] |= 0x80 >> rx;
    }
  }
}

inline std::string jsonString(const std::string &s) {
  std::string o = "\"";
  for (char c : s) {
    if (c == '"' || c == '\\') {
      o += '\\';
      o += c;
    } else if ((uint8_t)c < 0x20) {
      char b[8];
      snprintf(b, sizeof b, "\\u%04x", c);
      o += b;
    } else {
      o += c;
    }
  }
  return o + "\"";
}
