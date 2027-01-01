#include "Settings.h"

#include <ArduinoJson.h>
#include <Preferences.h>

static const int VERSION = 1;
static const char* const PREF_NAMESPACE = "Settings";
static const char* const PREF_JSON = "Json";

static const char* const LAYOUT_CODES[] = {"S1", "S2", "G1", "M2", "M3", "M4"};
static const int LAYOUT_VALUES[] = {1, 1, 1, 2, 3, 4};
static const int LAYOUT_COUNT = sizeof(LAYOUT_VALUES) / sizeof(LAYOUT_VALUES[0]);

// Same order as managed_pids. They are saved in the settings: do not rename them
static const char* const PID_KEYS[MANAGED_PIDS_COUNT] = {
  "battery", "egr", "egrError", "manifold", "dpfLevel", "dpfLast", "dpfRegen", "coolant", "oil",
  "cat11", "cat12", "cat21", "cat22", "load", "rpm"
};

struct RuleField {
  const char* key;
  AutoRule Settings::* rule;
  int min;
  int max;
};
static const RuleField RULES[] = {
  {"egrError", &Settings::egrError, 5, 60},
  {"battery", &Settings::battery, 0, 120},
  {"filter", &Settings::filter, 50, 100},
  {"coldEngine", &Settings::coldEngine, 30, 90}
};

int valuesOf(Layout layout) {
  return LAYOUT_VALUES[(int)layout];
}

const char* keyOf(managed_pids pid) {
  return PID_KEYS[pid];
}

Settings defaultSettings() {
  Settings settings = {};
  auto add = [&settings](Layout layout, managed_pids first) {
    ScreenSettings& screen = settings.screens[settings.screenCount++];
    screen.layout = layout;
    screen.isInLoop = true;
    for (int i = 0; i < valuesOf(layout); i++) {
      screen.pids[i] = (managed_pids)(first + i);
    }
  };
  add(Layout::S1, BATTERY_VOLTAGE);
  add(Layout::S1, COMMANDEDEGR);
  add(Layout::S1, EGRERROR);
  add(Layout::G1, MANIFOLDPRESSURE);
  add(Layout::S1, DPF_DIRT_LEVEL);
  add(Layout::S1, DPF_KMS_SINCE);
  add(Layout::S1, DPF_REGEN_STATUS);
  add(Layout::S1, ENG_COOLANT_TEMP);
  add(Layout::S1, OIL_TEMP);
  add(Layout::M4, CAT_TEMP_B1S1);
  add(Layout::S1, ENG_LOAD);
  add(Layout::G1, ENG_RPM);

  settings.loopSeconds = DEFAULT_LOOP_SECONDS;
  settings.resultSeconds = DEFAULT_REGENERATION_RESULT_SECONDS;
  settings.hasSplash = true;
  snprintf(settings.adapterName, sizeof(settings.adapterName), "%s", OBD_BT_DEVICE_NAME);
  settings.egrError = {true, DEFAULT_AUTO_EGR_ERROR_SECONDS};
  settings.battery = {true, DEFAULT_AUTO_BATTERY_SECONDS};
  settings.filter = {true, DEFAULT_AUTO_DPF_LEVEL};
  settings.coldEngine = {true, DEFAULT_AUTO_COOLANT_IS_COLD};
  return settings;
}

std::string settingsToJson(const Settings& settings) {
  JsonDocument json;
  json["version"] = VERSION;
  JsonArray screens = json["screens"].to<JsonArray>();
  for (int i = 0; i < settings.screenCount; i++) {
    const ScreenSettings& screen = settings.screens[i];
    JsonObject item = screens.add<JsonObject>();
    item["layout"] = LAYOUT_CODES[(int)screen.layout];
    JsonArray pids = item["pids"].to<JsonArray>();
    for (int j = 0; j < valuesOf(screen.layout); j++) {
      pids.add(PID_KEYS[screen.pids[j]]);
    }
    item["loop"] = screen.isInLoop;
  }
  json["loopSeconds"] = settings.loopSeconds;
  json["resultSeconds"] = settings.resultSeconds;
  json["splash"] = settings.hasSplash;
  json["adapter"] = settings.adapterName;
  for (const RuleField& field : RULES) {
    json["auto"][field.key]["on"] = (settings.*field.rule).isEnabled;
    json["auto"][field.key]["limit"] = (settings.*field.rule).limit;
  }

  std::string text;
  serializeJson(json, text);
  return text;
}

// Position of the text in the list, -1 if it is missing or is not a text
static int find(JsonVariantConst text, const char* const* list, int count) {
  if (!text.is<const char*>()) {
    return -1;
  }
  for (int i = 0; i < count; i++) {
    if (strcmp(text.as<const char*>(), list[i]) == 0) {
      return i;
    }
  }
  return -1;
}

static bool readNumber(JsonVariantConst json, int min, int max, int& value) {
  if (!json.is<int>() || json.as<int>() < min || json.as<int>() > max) {
    return false;
  }
  value = json.as<int>();
  return true;
}

static bool readFlag(JsonVariantConst json, bool& value) {
  if (!json.is<bool>()) {
    return false;
  }
  value = json.as<bool>();
  return true;
}

static bool readScreen(JsonVariantConst json, ScreenSettings& screen) {
  int layout = find(json["layout"], LAYOUT_CODES, LAYOUT_COUNT);
  JsonArrayConst pids = json["pids"];
  if (layout < 0 || (int)pids.size() != LAYOUT_VALUES[layout]) {
    return false;
  }
  screen.layout = (Layout)layout;
  for (int i = 0; i < LAYOUT_VALUES[layout]; i++) {
    int pid = find(pids[i], PID_KEYS, MANAGED_PIDS_COUNT);
    if (pid < 0) {
      return false;
    }
    screen.pids[i] = (managed_pids)pid;
  }
  return readFlag(json["loop"], screen.isInLoop);
}

static bool readAdapterName(JsonVariantConst json, char* name) {
  const char* text = json.as<const char*>();
  if (text == NULL || strlen(text) > Settings::MAX_ADAPTER_NAME || text[strspn(text, " ")] == '\0') {
    return false;
  }
  strcpy(name, text);
  return true;
}

bool settingsFromJson(const char* text, size_t length, Settings& settings) {
  JsonDocument document;
  if (deserializeJson(document, text, length)) {
    return false;
  }
  JsonVariantConst json = document;
  if (json["version"] != VERSION) {
    return false;
  }

  Settings read = {};
  JsonArrayConst screens = json["screens"];
  if (screens.size() < 1 || screens.size() > Settings::MAX_SCREENS) {
    return false;
  }
  for (JsonVariantConst screen : screens) {
    if (!readScreen(screen, read.screens[read.screenCount++])) {
      return false;
    }
  }
  if (!readNumber(json["loopSeconds"], 2, 30, read.loopSeconds) ||
      !readNumber(json["resultSeconds"], 5, 60, read.resultSeconds) ||
      !readFlag(json["splash"], read.hasSplash) ||
      !readAdapterName(json["adapter"], read.adapterName)) {
    return false;
  }
  for (const RuleField& field : RULES) {
    JsonVariantConst rule = json["auto"][field.key];
    AutoRule& value = read.*field.rule;
    if (!readFlag(rule["on"], value.isEnabled) || !readNumber(rule["limit"], field.min, field.max, value.limit)) {
      return false;
    }
  }

  settings = read;
  return true;
}

Settings loadSettings() {
  Settings settings = defaultSettings();
  Preferences preferences;
  preferences.begin(PREF_NAMESPACE, false);
  String json = preferences.getString(PREF_JSON, "");
  settingsFromJson(json.c_str(), json.length(), settings);
  preferences.end();
  return settings;
}

bool saveSettings(const Settings& settings) {
  std::string json = settingsToJson(settings);
  Preferences preferences;
  preferences.begin(PREF_NAMESPACE, false);
  bool isSaved = preferences.putString(PREF_JSON, json.c_str()) == json.size();
  preferences.end();
  return isSaved;
}
