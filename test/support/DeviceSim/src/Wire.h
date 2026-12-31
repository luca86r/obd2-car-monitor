// I2C bus with an SSD1306 panel attached: what the firmware sends ends up in sim::panel.
#pragma once

#include "Arduino.h"
#include <vector>

class TwoWire : public Print {
public:
  bool begin() { return true; }
  void end() {}
  void setClock(uint32_t) {}
  void beginTransmission(uint8_t) { buffer.clear(); }
  uint8_t endTransmission(bool stop = true);
  size_t requestFrom(uint8_t, size_t, bool = true) { return 0; }
  int available() { return 0; }
  int read() { return -1; }
  size_t write(uint8_t c) override { buffer.push_back(c); return 1; }
  using Print::write;

private:
  std::vector<uint8_t> buffer;
};
extern TwoWire Wire;
