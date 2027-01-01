// NVS storage. The content outlives the process, so tests can power-cycle the device.
#pragma once

#include "Arduino.h"

class Preferences {
public:
  bool begin(const char *name, bool readOnly = false, const char *partition = nullptr);
  void end() { ns.clear(); }
  bool remove(const char *key);
  size_t putInt(const char *key, int32_t value);
  size_t putBool(const char *key, bool value);
  size_t putString(const char *key, const char *value);
  size_t putString(const char *key, String value) { return putString(key, value.c_str()); }
  int32_t getInt(const char *key, int32_t defaultValue = 0);
  bool getBool(const char *key, bool defaultValue = false);
  String getString(const char *key, String defaultValue = String());

private:
  std::string ns;
  size_t put(const char *key, const std::string &value, size_t size);
};
