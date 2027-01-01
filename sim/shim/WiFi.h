#pragma once
#include "Arduino.h"

// Sanal WiFi: yalnızca taramada görünen ağlara bağlanılabilir.
enum { WL_CONNECTED = 3, WL_DISCONNECTED = 6 };
enum { WIFI_STA = 1, WIFI_AP_STA = 3 };
enum { WIFI_POWER_8_5dBm = 34, WIFI_POWER_19_5dBm = 78 };
#define WIFI_SCAN_RUNNING (-1)
#define WIFI_SCAN_FAILED (-2)

struct IPAddress {
  String s;
  String toString() const { return s; }
};

class WiFiShim {
  static constexpr const char *NETS[] = {"Sim Ev", "Sim Ofis"};
  String ssid;
  uint32_t connectAt = 0, scanAt = 0;
 public:
  void persistent(bool) {}
  void mode(int) {}
  void setHostname(const char *) {}
  void setTxPower(int) {}
  void begin(const char *s, const char *) {
    ssid = s;
    connectAt = millis() + 1500;
  }
  void disconnect() { ssid.clear(); }
  int status() {
    for (auto n : NETS)
      if (ssid == n && millis() >= connectAt) return WL_CONNECTED;
    return WL_DISCONNECTED;
  }
  void softAP(const char *, const char *) {}
  void softAPdisconnect(bool) {}
  int softAPgetStationNum() { return 0; }
  IPAddress softAPIP() { return {"192.168.4.1"}; }
  IPAddress localIP() { return {"192.168.1.42"}; }
  void scanNetworks(bool) { scanAt = millis() + 1500; }
  int scanComplete() {
    return !scanAt ? WIFI_SCAN_FAILED : millis() < scanAt ? WIFI_SCAN_RUNNING : 2;
  }
  void scanDelete() { scanAt = 0; }
  String SSID(int i) { return NETS[i]; }
  int RSSI(int i) { return -50 - 20 * i; }
};
inline WiFiShim WiFi;
