#pragma once
struct MDNSShim {
  bool begin(const char *) { return true; }
  void end() {}
  void addService(const char *, const char *, int) {}
};
inline MDNSShim MDNS;
