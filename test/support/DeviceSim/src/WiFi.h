// Access point only. The phones are sim::wifi.stations.
#pragma once

#include "Arduino.h"

class IPAddress {
public:
  IPAddress(uint8_t a, uint8_t b, uint8_t c, uint8_t d) : bytes{a, b, c, d} {}
  uint8_t bytes[4];
};

enum wifi_mode_t { WIFI_OFF, WIFI_AP };

struct WiFiClass {
  void persistent(bool) {}
  bool mode(wifi_mode_t mode);
  bool softAPConfig(IPAddress, IPAddress, IPAddress) { return true; }
  bool softAP(const char *name, const char *password, int channel, int hidden, int maxStations);
  uint8_t softAPgetStationNum();
};
inline WiFiClass WiFi;
