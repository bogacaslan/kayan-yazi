#pragma once
#include <filesystem>
#include <fstream>
#include <iterator>
#include "Arduino.h"

// Her anahtar SIM_DATA klasöründe bir dosya.
class Preferences {
  std::filesystem::path path(const char *k) { return std::filesystem::path(SIM_DATA) / k; }
 public:
  bool begin(const char *, bool) { return std::filesystem::create_directories(SIM_DATA) || true; }
  bool isKey(const char *k) { return std::filesystem::exists(path(k)); }
  void remove(const char *k) { std::filesystem::remove(path(k)); }
  String getString(const char *k) {
    std::ifstream f(path(k), std::ios::binary);
    return std::string(std::istreambuf_iterator<char>(f), {});
  }
  void putString(const char *k, const String &v) { std::ofstream(path(k), std::ios::binary) << v; }
  uint8_t getUChar(const char *k, uint8_t d) { return isKey(k) ? getString(k).toInt() : d; }
  void putUChar(const char *k, uint8_t v) { putString(k, std::to_string(v)); }
  bool getBool(const char *k, bool d) { return getUChar(k, d); }
  void putBool(const char *k, bool v) { putUChar(k, v); }
};
