// Writing of a new firmware. The accepted one ends in sim::installedFirmware.
#pragma once

#include "Arduino.h"

#define UPDATE_SIZE_UNKNOWN 0xFFFFFFFF

class UpdateClass {
public:
  bool begin(size_t size);
  size_t write(uint8_t *data, size_t size);
  bool end(bool evenIfRemaining);
  void abort();

private:
  bool isRunning = false;
  std::string received;
};
inline UpdateClass Update;
