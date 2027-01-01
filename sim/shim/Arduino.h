#pragma once
// Firmware'in kullandığı Arduino/ESP32 API'lerinin bilgisayar karşılığı.
#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <string>
#include <thread>

#define PROGMEM
#define HIGH 1
#define LOW 0
#define OUTPUT 1
#define INPUT_PULLUP 2
#define MSBFIRST 1
#define constrain(v, lo, hi) ((v) < (lo) ? (lo) : (v) > (hi) ? (hi) : (v))

class String : public std::string {
 public:
  using std::string::string;
  String() {}
  String(const std::string &s) : std::string(s) {}
  bool isEmpty() const { return empty(); }
  long toInt() const { return atol(c_str()); }
};

inline bool isDigit(int c) { return c >= '0' && c <= '9'; }

inline uint32_t millis() {
  using namespace std::chrono;
  static const auto start = steady_clock::now();
  return duration_cast<milliseconds>(steady_clock::now() - start).count();
}
inline void delay(uint32_t ms) { std::this_thread::sleep_for(std::chrono::milliseconds(ms)); }

void pinMode(int pin, int mode);
void digitalWrite(int pin, int value);
int digitalRead(int pin);
void shiftOut(int dataPin, int clockPin, int order, uint8_t value);

struct SerialShim {
  void begin(long) {}
  void println(const String &s) { printf("[seri] %s\n", s.c_str()); fflush(stdout); }
};
inline SerialShim Serial;

struct EspShim {
  uint64_t getEfuseMac() { return 0x51A000000000ULL; }
  void restart();
};
inline EspShim ESP;

// FreeRTOS
typedef std::mutex *SemaphoreHandle_t;
typedef uint32_t TickType_t;
#define portMAX_DELAY 0xFFFFFFFF
#define pdMS_TO_TICKS(ms) (ms)
inline SemaphoreHandle_t xSemaphoreCreateMutex() { return new std::mutex; }
inline void xSemaphoreTake(SemaphoreHandle_t m, TickType_t) { m->lock(); }
inline void xSemaphoreGive(SemaphoreHandle_t m) { m->unlock(); }
inline TickType_t xTaskGetTickCount() { return millis(); }
inline void vTaskDelayUntil(TickType_t *wake, TickType_t ticks) {
  *wake += ticks;
  int32_t left = *wake - millis();
  if (left > 0) delay(left);
}
inline void xTaskCreate(void (*fn)(void *), const char *, int, void *arg, int, void *) {
  std::thread(fn, arg).detach();
}
