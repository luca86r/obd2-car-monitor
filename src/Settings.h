#pragma once

#include <string>

#include "config.h"
#include "ELM327Manager.h"

// The layouts to choose from. The codes are the ones of the methods of Screens
enum class Layout : uint8_t {
  S1, // number
  S2, // chart of the last minute
  G1, // arc
  M2, // two values
  M3, // three values
  M4  // four values
};

struct ScreenSettings {
  Layout layout;
  managed_pids pids[4]; // only the first valuesOf(layout) count
  bool isInLoop;
};

struct AutoRule {
  bool isEnabled;
  int limit;
};

// Everything that can be changed from the web page. The screen of the trouble codes always comes after the others
struct Settings {
  static const int MAX_SCREENS = 20;
  static const int MAX_ADAPTER_NAME = 63; // in bytes

  ScreenSettings screens[MAX_SCREENS];
  int screenCount;
  int loopSeconds;   // of each screen, in loop mode
  int resultSeconds; // of the result of a DPF regeneration
  bool hasSplash;
  char adapterName[MAX_ADAPTER_NAME + 1];

  // Automatic mode, in order of priority
  AutoRule egrError;   // seconds after the engine stops
  AutoRule battery;    // with the engine off, and for these seconds from the start
  AutoRule filter;     // from this DPF level, in %
  AutoRule coldEngine; // below this coolant temperature
};

int valuesOf(Layout layout);
const char* keyOf(managed_pids pid); // the name of a PID in the JSON

Settings defaultSettings();
std::string settingsToJson(const Settings& settings);
bool settingsFromJson(const char* json, size_t length, Settings& settings); // false, and no change, unless all is valid

Settings loadSettings(); // the default ones if there is nothing valid in the flash memory
bool saveSettings(const Settings& settings);
