#pragma once
#include <Arduino.h>
#include "config.h"
#include "text.h"

// Zincirlenmiş MAX7219 sürücüsü.
class Matrix {
 public:
  void begin() {
    pinMode(PIN_CS, OUTPUT);
    pinMode(PIN_CLK, OUTPUT);
    pinMode(PIN_DIN, OUTPUT);
    digitalWrite(PIN_CS, HIGH);
    digitalWrite(PIN_CLK, LOW);
  }

  // Ayarlar her seferinde baştan yazılır: kablo paraziti bir modülün ayarını
  // bozarsa ekran kendiliğinden düzelir.
  void configure(uint8_t brightness, bool on) {
    sendAll(0x0F, 0); // test modu kapalı
    sendAll(0x09, 0); // rakam çözücü kapalı
    sendAll(0x0B, 7); // 8 satırın hepsi
    sendAll(0x0A, brightness & 0x0F);
    sendAll(0x0C, on ? 1 : 0);
  }

  void show(const uint8_t cols[WIDTH], uint8_t rotation, bool reversed) {
    uint8_t rows[8][MODULES];
    mapRows(cols, rotation, reversed, rows);
    for (int y = 0; y < 8; y++) send(y + 1, rows[y]);
  }

 private:
  void sendAll(uint8_t reg, uint8_t value) {
    uint8_t data[MODULES];
    memset(data, value, sizeof data);
    send(reg, data);
  }

  void send(uint8_t reg, const uint8_t data[MODULES]) {
    digitalWrite(PIN_CS, LOW);
    for (int i = 0; i < MODULES; i++) {
      shiftOut(PIN_DIN, PIN_CLK, MSBFIRST, reg);
      shiftOut(PIN_DIN, PIN_CLK, MSBFIRST, data[i]);
    }
    digitalWrite(PIN_CS, HIGH);
  }
};
