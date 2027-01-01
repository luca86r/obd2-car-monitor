// The setup from the web page: how to enter and leave it, what the page can send, and what the settings change.
#include <Arduino.h>
#include <Scenario.h>
#include <Screen.h>

#include "../../src/ChartHistory.h"
#include "../../src/Settings.h"

void setup();
void loop();

const uint8_t BUTTON_PIN = 13;

void setUp() {}
void tearDown() {}

// ---------------------------------------------------------------- driving the device

static bool runUntil(const std::function<bool()> &condition, uint32_t limitMs) {
  double end = sim::nowMs() + limitMs;
  while (!condition()) {
    if (sim::nowMs() >= end || sim::hasRestarted) return condition();
    loop();
  }
  return true;
}
static void runFor(uint32_t ms) { runUntil([] { return false; }, ms); }
#define ASSERT_WITHIN_MS(limitMs, ...) \
  TEST_ASSERT_TRUE_MESSAGE(runUntil([&] { return __VA_ARGS__; }, limitMs), "did not happen in " #limitMs " ms: " #__VA_ARGS__)

static void press(uint32_t ms) {
  sim::setPin(BUTTON_PIN, LOW);
  runFor(ms);
  sim::setPin(BUTTON_PIN, HIGH);
}
static void click() { press(120); runFor(700); }

static void start() {
  setup();
  ASSERT_WITHIN_MS(60000, sim::liveTasks() == 1 && valueShows("12.60", "v"));
}
static bool networkShows() { return screenShows("OBD2-SETUP"); }

static void startSetup() {
  sim::flash.values["OBD2CarMonitor/StartSetup"] = "1";
  setup();
  ASSERT_WITHIN_MS(100, networkShows());
}

static const sim::Response &send(sim::Request request, bool isFromPage = true) {
  if (isFromPage) request.headers["X-Setup"] = "1";
  sim::request(request);
  runFor(50);
  return sim::response;
}
static const sim::Response &save(const Settings &settings, const char *path = "/api/settings") {
  return send({"POST", path, settingsToJson(settings)});
}

static void setScreens(Settings &settings, const std::vector<ScreenSettings> &list) {
  settings.screenCount = 0;
  for (const ScreenSettings &screen : list) settings.screens[settings.screenCount++] = screen;
}
// Boots with these settings, as if they had been saved from the page
static void bootWith(const Settings &settings, const std::function<void()> &scenario) {
  boot([&] {
    TEST_ASSERT_TRUE(saveSettings(settings));
    scenario();
  });
}

// ---------------------------------------------------------------- settings

void test_the_settings_survive_the_conversion() {
  Settings settings = defaultSettings();
  while (settings.screenCount < Settings::MAX_SCREENS)
    settings.screens[settings.screenCount++] = {Layout::M4, {MANIFOLDPRESSURE, MANIFOLDPRESSURE, EGRERROR, EGRERROR}, false};
  settings.loopSeconds = 30;
  settings.hasSplash = false;
  settings.filter = {false, 95};
  strcpy(settings.adapterName, "\"Adattatore\" \\ è <b>");
  std::string json = settingsToJson(settings);
  TEST_ASSERT_TRUE(json.size() < 4000 - 6 * Settings::MAX_ADAPTER_NAME); // the longest text in the flash memory
  Settings read = defaultSettings();
  TEST_ASSERT_TRUE(settingsFromJson(json.c_str(), json.size(), read));
  TEST_ASSERT_EQUAL_STRING(json.c_str(), settingsToJson(read).c_str());
}

void test_wrong_settings_are_refused() {
  const std::string good = settingsToJson(defaultSettings());
  const std::pair<const char *, const char *> CHANGES[] = {
      {"\"version\":1", "\"version\":2"},
      {"\"layout\":\"S1\"", "\"layout\":\"X1\""},
      {"\"layout\":\"S1\"", "\"layout\":7"},
      {"\"layout\":\"S1\"", "\"layout\":\"M2\""}, // one value instead of two
      {"\"battery\"", "\"unknown\""},
      {"\"loopSeconds\":5", "\"loopSeconds\":0"},
      {"\"loopSeconds\":5", "\"loopSeconds\":\"5\""},
      {"\"loopSeconds\":5", "\"loopSeconds\":99999999999"},
      {"\"resultSeconds\":15,", ""},
      {"\"splash\":true", "\"splash\":1"},
      {"vLinker MC-Android", "  "},
      {"vLinker MC-Android", "1234567890123456789012345678901234567890123456789012345678901234"},
      {"\"limit\":80", "\"limit\":101"},
      {"\"loop\":true", "\"loop\":null"},
      {"}}}", ""},
  };
  for (auto &change : CHANGES) {
    std::string json = good;
    size_t at = json.find(change.first);
    TEST_ASSERT_TRUE_MESSAGE(at != std::string::npos, change.first);
    json.replace(at, strlen(change.first), change.second);
    Settings settings = defaultSettings();
    TEST_ASSERT_FALSE_MESSAGE(settingsFromJson(json.c_str(), json.size(), settings), change.second);
    TEST_ASSERT_EQUAL_STRING(good.c_str(), settingsToJson(settings).c_str());
  }
  for (const char *json : {"", "null", "[]", "{}", "{\"version\":1,\"screens\":[]}"}) {
    Settings settings;
    TEST_ASSERT_FALSE_MESSAGE(settingsFromJson(json, strlen(json), settings), json);
  }
}

void test_damaged_settings_do_not_stop_the_device() {
  boot([] {
    sim::flash.values["Settings/Json"] = "{\"version\":1,\"scr";
    start();
    ASSERT_SHOWS("Battery");
  });
}

void test_chart_history() {
  const unsigned long PERIOD = ChartHistory::PERIOD_MS;
  ChartHistory history;
  float values[ChartHistory::POINTS];
  history.copyTo(values);
  TEST_ASSERT_TRUE(isnan(values[0]) && isnan(values[127]));

  unsigned long now = 100 * PERIOD;
  history.add(1, now);
  history.add(9, now + PERIOD - 1); // too early
  history.add(2, now + PERIOD);
  history.add(3, now + 4 * PERIOD); // two are missing
  history.copyTo(values);
  TEST_ASSERT_EQUAL_FLOAT(3, values[127]);
  TEST_ASSERT_TRUE(isnan(values[126]) && isnan(values[125]));
  TEST_ASSERT_EQUAL_FLOAT(2, values[124]);
  TEST_ASSERT_EQUAL_FLOAT(1, values[123]);

  history.add(4, now + 1000000); // more than a minute later
  history.copyTo(values);
  TEST_ASSERT_EQUAL_FLOAT(4, values[127]);
  for (int i = 0; i < 127; i++) TEST_ASSERT_TRUE(isnan(values[i]));
}

// ---------------------------------------------------------------- what the settings change

void test_every_layout_is_shown_in_the_chosen_order() {
  Settings settings = defaultSettings();
  setScreens(settings, {{Layout::M3, {BATTERY_VOLTAGE, OIL_TEMP, ENG_RPM}, true},
                        {Layout::M2, {ENG_COOLANT_TEMP, ENG_LOAD}, true},
                        {Layout::S2, {OIL_TEMP}, true},
                        {Layout::M4, {BATTERY_VOLTAGE, ENG_LOAD, OIL_TEMP, ENG_COOLANT_TEMP}, true}});
  bootWith(settings, [] {
    start();
    ASSERT_SHOWS("Battery");
    ASSERT_WITHIN_MS(3000, valueShows("95", "C"));
    ASSERT_SHOWS("RPM");
    click();
    ASSERT_SHOWS("ECT");
    ASSERT_WITHIN_MS(3000, valueShows("90", "C") && valueShows("30", "%"));
    click();
    ASSERT_SHOWS("Oil", 1, false, 0, 12); // below the icon, only in the chart
    ASSERT_WITHIN_MS(3000, valueShows("95", "C"));
    click();
    ASSERT_WITHIN_MS(3000, valueShows("12.6", "v") || valueShows("12.60", "v"));
    ASSERT_SHOWS("Load");
    click();
    ASSERT_SHOWS("TROUBLE CODES", 1, true);
    click();
    TEST_ASSERT_TRUE(badgeShows('L'));
  });
}

void test_the_chart_goes_on_while_other_screens_are_shown() {
  Settings settings = defaultSettings();
  setScreens(settings, {{Layout::S1, {BATTERY_VOLTAGE}, true}, {Layout::S2, {MANIFOLDPRESSURE}, true}});
  bootWith(settings, [] {
    start();
    double since = sim::nowMs();
    for (int i = 0; i < 70; i++) {
      sim::car.manifoldPressure = i % 2 ? 180 : 120;
      runFor(1000);
    }
    int reads = sim::dongle.count("010B", since);
    TEST_ASSERT_TRUE(reads > 70 && reads < 170); // about two a second, not as many as possible
    click();
    ASSERT_SHOWS("Manifold");
    int columns = 0;
    for (int x = 0; x < 128; x++)
      for (int y = 26; y < 62; y++)
        if (sim::panel.pixel(x, y)) { columns++; break; }
    TEST_ASSERT_TRUE(columns > 120);
  });
}

void test_the_loop_skips_the_screens_left_out() {
  Settings settings = defaultSettings();
  setScreens(settings, {{Layout::S1, {BATTERY_VOLTAGE}, true}, {Layout::S1, {OIL_TEMP}, false}, {Layout::S1, {ENG_LOAD}, true}});
  settings.loopSeconds = 3;
  bootWith(settings, [] {
    start();
    click();
    ASSERT_SHOWS("Oil"); // the button does not skip it
    click();
    click();
    click();
    TEST_ASSERT_TRUE(badgeShows('L'));
    bool isOilSeen = false;
    ASSERT_WITHIN_MS(4000, screenShows("Battery"));
    double batterySince = sim::nowMs();
    ASSERT_WITHIN_MS(4000, (isOilSeen |= screenShows("Oil")) || screenShows("Load"));
    TEST_ASSERT_FLOAT_WITHIN(300, 3000, sim::nowMs() - batterySince);
    ASSERT_WITHIN_MS(4000, screenShows("TROUBLE CODES", 1, true));
    ASSERT_WITHIN_MS(4000, screenShows("Battery"));
    TEST_ASSERT_FALSE(isOilSeen);
  });
}

void test_the_automatic_rules_can_be_changed() {
  Settings settings = defaultSettings();
  setScreens(settings, {{Layout::S1, {BATTERY_VOLTAGE}, true}, {Layout::S1, {ENG_LOAD}, true}});
  settings.battery.isEnabled = false;
  settings.egrError.isEnabled = false;
  settings.filter.limit = 60;
  settings.coldEngine.limit = 40;
  bootWith(settings, [] {
    sim::car.rpm = 900;
    start();
    click();
    press(1200);
    runFor(3000);
    TEST_ASSERT_TRUE(badgeShows('A'));
    ASSERT_SHOWS("Load"); // within the first 30 seconds: no battery
    sim::car.coolantTemp = 39;
    ASSERT_WITHIN_MS(5000, screenShows("ECT"));
    sim::car.coolantTemp = 41;
    ASSERT_WITHIN_MS(5000, screenShows("Load"));
    sim::car.dpfDirtLevel = 61;
    ASSERT_WITHIN_MS(15000, screenShows("DPF level"));
    sim::car.dpfDirtLevel = 20;
    ASSERT_WITHIN_MS(15000, screenShows("Load"));
    sim::car.rpm = 0;
    runFor(3000);
    ASSERT_SHOWS("Load"); // neither the EGR error nor the battery
  });
}

void test_the_opening_animation_can_be_switched_off() {
  Settings settings = defaultSettings();
  settings.hasSplash = false;
  bootWith(settings, [] {
    setup();
    delay(300);
    ASSERT_SHOWS("to OBD2 dongle");
  });
}

void test_a_saved_screen_that_no_longer_exists_is_ignored() {
  Settings settings = defaultSettings();
  setScreens(settings, {{Layout::S1, {BATTERY_VOLTAGE}, true}, {Layout::S1, {ENG_LOAD}, true}});
  bootWith(settings, [] {
    sim::flash.values["OBD2CarMonitor/ShowedScreen"] = "9";
    start();
    ASSERT_SHOWS("Battery");
  });
}

// ---------------------------------------------------------------- entering and leaving

void test_five_seconds_on_the_button_open_the_setup() {
  FlashChip flash;
  boot(flash, [] {
    start();
    sim::setPin(BUTTON_PIN, LOW);
    runFor(3000);
    ASSERT_SHOWS("to open the setup");
    TEST_ASSERT_FALSE(sim::hasRestarted);
    ASSERT_WITHIN_MS(2300, sim::hasRestarted);
    TEST_ASSERT_EQUAL(0, sim::flash.writes["OBD2CarMonitor/PidsAuto"]); // the long press did not change the mode
  });
  boot(flash, [] {
    sim::setPin(BUTTON_PIN, LOW); // still held down
    setup();
    ASSERT_WITHIN_MS(100, networkShows());
    TEST_ASSERT_TRUE(sim::wifi.isOn && sim::isBluetoothMemoryReleased);
    TEST_ASSERT_EQUAL_STRING("01234567", sim::wifi.password.c_str());
    ASSERT_SHOWS("01234567");
    runFor(2000);
    for (int i = 0; i < 3; i++) { // the contacts bounce
      sim::setPin(BUTTON_PIN, i % 2 ? LOW : HIGH);
      runFor(5);
    }
    runFor(2000);
    TEST_ASSERT_FALSE(sim::hasRestarted);
    press(120);
    TEST_ASSERT_TRUE(sim::hasRestarted);
  });
  boot(flash, [] { // back to normal, in the mode of before
    start();
    TEST_ASSERT_FALSE(sim::wifi.isOn);
    TEST_ASSERT_FALSE(badgeShows('A'));
  });
}

void test_a_shorter_press_changes_only_the_mode() {
  boot([] {
    start();
    press(3000);
    runFor(500);
    TEST_ASSERT_TRUE(badgeShows('A'));
    runFor(4000);
    TEST_ASSERT_FALSE(sim::hasRestarted);
    TEST_ASSERT_EQUAL_STRING("1", sim::flash.values["OBD2CarMonitor/PidsAuto"].c_str());
  });
}

// loop() is blocked by the search, and this is when a wrong name of the adapter has to be corrected
static void holdTheButton(void *) {
  delay(12000);
  sim::setPin(BUTTON_PIN, LOW);
  delay(6000);
  sim::setPin(BUTTON_PIN, HIGH);
  for (;;) delay(1000);
}
static double restartedMs = 0;
static void watchRestart(void *) {
  while (!sim::hasRestarted) delay(10);
  restartedMs = sim::nowMs();
  for (;;) delay(1000);
}
void test_the_setup_opens_also_while_searching_the_dongle() {
  boot([] {
    sim::dongle.inRange = false;
    setup();
    double since = sim::nowMs();
    xTaskCreatePinnedToCore(holdTheButton, "holdTheButton", 1000, NULL, 0, NULL, 0);
    xTaskCreatePinnedToCore(watchRestart, "watchRestart", 1000, NULL, 0, NULL, 0);
    runFor(30000);
    TEST_ASSERT_TRUE(sim::hasRestarted);
    TEST_ASSERT_FLOAT_WITHIN(400, 17000, restartedMs - since);
    TEST_ASSERT_EQUAL_STRING("1", sim::flash.values["OBD2CarMonitor/StartSetup"].c_str());
  });
}

void test_the_setup_ends_if_nobody_connects() {
  boot([] {
    startSetup();
    TEST_ASSERT_EQUAL_STRING("0", sim::flash.values["OBD2CarMonitor/StartSetup"].c_str()); // only once
    runFor(200000);
    sim::wifi.stations = 1;
    ASSERT_WITHIN_MS(100, screenShows("Open the page"));
    ASSERT_SHOWS("SETUP", 1, true);
    runFor(400000);
    TEST_ASSERT_FALSE(sim::hasRestarted);
    sim::wifi.stations = 0;
    ASSERT_WITHIN_MS(100, networkShows());
    runFor(299000);
    TEST_ASSERT_FALSE(sim::hasRestarted);
    ASSERT_WITHIN_MS(2000, sim::hasRestarted);
  });
}

// ---------------------------------------------------------------- requests of the page

void test_the_page_and_its_data() {
  boot([] {
    startSetup();
    const sim::Response &page = send({"GET", "/"}, false);
    TEST_ASSERT_EQUAL(200, page.code);
    TEST_ASSERT_EQUAL_STRING("gzip", page.headers.at("Content-Encoding").c_str());
    TEST_ASSERT_TRUE(page.body.size() > 10000 && page.body.substr(0, 2) == "\x1f\x8b");

    // What phones ask to find out whether the network has internet
    const sim::Response &other = send({"GET", "/generate_204"}, false);
    TEST_ASSERT_EQUAL(302, other.code);
    TEST_ASSERT_EQUAL_STRING("http://192.168.4.1/", other.headers.at("Location").c_str());

    const sim::Response &data = send({"GET", "/api/settings"}, false);
    TEST_ASSERT_EQUAL(200, data.code);
    std::string expected; // the same data as web/preview.py uses
    if (getenv("UPDATE_SCREENS")) std::ofstream("web/example.json") << data.body << "\n";
    std::getline(std::ifstream("web/example.json"), expected);
    TEST_ASSERT_EQUAL_STRING_MESSAGE(expected.c_str(), data.body.c_str(), "run the tests with UPDATE_SCREENS=1");
  });
}

void test_the_settings_saved_from_the_page_are_used() {
  FlashChip flash;
  boot(flash, [] {
    sim::flash.values["Bluetooth/MACAddress"] = "aa:bb:cc:dd:ee:ff";
    startSetup();
    Settings settings = defaultSettings();
    setScreens(settings, {{Layout::S1, {ENG_LOAD}, true}});
    TEST_ASSERT_EQUAL(200, save(settings).code);
    TEST_ASSERT_FALSE(sim::hasRestarted); // the answer has the time to arrive
    ASSERT_WITHIN_MS(1500, sim::hasRestarted);
    TEST_ASSERT_EQUAL(1, sim::flash.values.count("Bluetooth/MACAddress"));
  });
  boot(flash, [] {
    setup();
    ASSERT_WITHIN_MS(60000, screenShows("Load") && valueShows("30", "%"));
    TEST_ASSERT_EQUAL(0, sim::discoveries);
  });
}

void test_another_adapter_is_searched_again() {
  FlashChip flash;
  boot(flash, [] {
    sim::flash.values["Bluetooth/MACAddress"] = "aa:bb:cc:dd:ee:ff";
    startSetup();
    Settings settings = defaultSettings();
    strcpy(settings.adapterName, "OBDII");
    TEST_ASSERT_EQUAL(200, save(settings).code);
    TEST_ASSERT_EQUAL(0, sim::flash.values.count("Bluetooth/MACAddress"));
  });
  boot(flash, [] {
    sim::otherBluetoothDevices = {{"vLinker MC-Android", "11:11:11:11:11:11"}};
    sim::dongle.name = "OBDII";
    start();
    TEST_ASSERT_EQUAL_STRING(sim::dongle.mac.c_str(), sim::flash.values["Bluetooth/MACAddress"].c_str());
  });
  boot([] { // the same name, but the user asks for a new search
    sim::flash.values["Bluetooth/MACAddress"] = "aa:bb:cc:dd:ee:ff";
    startSetup();
    TEST_ASSERT_EQUAL(200, save(defaultSettings(), "/api/settings?forget=1").code);
    TEST_ASSERT_EQUAL(0, sim::flash.values.count("Bluetooth/MACAddress"));
  });
}

void test_wrong_requests_change_nothing() {
  boot([] {
    startSetup();
    std::string good = settingsToJson(defaultSettings());
    TEST_ASSERT_EQUAL(403, send({"POST", "/api/settings", good}, false).code); // from another site
    TEST_ASSERT_EQUAL(400, send({"POST", "/api/settings", "{}"}).code);
    TEST_ASSERT_EQUAL(400, send({"POST", "/api/settings", ""}).code);
    TEST_ASSERT_EQUAL(400, send({"POST", "/api/update", ""}).code); // no file
    runFor(3000);
    TEST_ASSERT_FALSE(sim::hasRestarted);
    TEST_ASSERT_EQUAL(0, sim::flash.values.count("Settings/Json"));
  });
}

static std::string firmware(size_t size) {
  std::string data(size, 'x');
  data[0] = (char)0xE9;
  data.replace(32, 4, "\x32\x54\xCD\xAB");
  return data;
}

void test_update_from_the_page() {
  boot([] {
    startSetup();
    std::string good = firmware(50000), bootloader = good;
    bootloader[32] = 'x';
    sim::Request request = {"POST", "/api/update"};
    request.hasFile = true;

    request.body = good;
    TEST_ASSERT_EQUAL(403, send(request, false).code);
    request.body = bootloader;
    TEST_ASSERT_EQUAL(400, send(request).code);
    request.body = "\xE9";
    TEST_ASSERT_EQUAL(400, send(request).code);
    request.body = "";
    TEST_ASSERT_EQUAL(400, send(request).code);
    request.body = firmware(sim::FIRMWARE_LIMIT + 1);
    TEST_ASSERT_EQUAL(400, send(request).code);
    request.body = good;
    request.isInterrupted = true;
    TEST_ASSERT_EQUAL(0, send(request).code);
    runFor(3000);
    TEST_ASSERT_FALSE(sim::hasRestarted);
    TEST_ASSERT_EQUAL(0, sim::installedFirmware.size());
    TEST_ASSERT_TRUE(networkShows());

    request.isInterrupted = false;
    TEST_ASSERT_EQUAL(200, send(request).code);
    ASSERT_SHOWS("Do not switch off");
    TEST_ASSERT_TRUE(sim::installedFirmware == good);
    ASSERT_WITHIN_MS(1500, sim::hasRestarted);
  });
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_the_settings_survive_the_conversion);
  RUN_TEST(test_wrong_settings_are_refused);
  RUN_TEST(test_damaged_settings_do_not_stop_the_device);
  RUN_TEST(test_chart_history);
  RUN_TEST(test_every_layout_is_shown_in_the_chosen_order);
  RUN_TEST(test_the_chart_goes_on_while_other_screens_are_shown);
  RUN_TEST(test_the_loop_skips_the_screens_left_out);
  RUN_TEST(test_the_automatic_rules_can_be_changed);
  RUN_TEST(test_the_opening_animation_can_be_switched_off);
  RUN_TEST(test_a_saved_screen_that_no_longer_exists_is_ignored);
  RUN_TEST(test_five_seconds_on_the_button_open_the_setup);
  RUN_TEST(test_a_shorter_press_changes_only_the_mode);
  RUN_TEST(test_the_setup_opens_also_while_searching_the_dongle);
  RUN_TEST(test_the_setup_ends_if_nobody_connects);
  RUN_TEST(test_the_page_and_its_data);
  RUN_TEST(test_the_settings_saved_from_the_page_are_used);
  RUN_TEST(test_another_adapter_is_searched_again);
  RUN_TEST(test_wrong_requests_change_nothing);
  RUN_TEST(test_update_from_the_page);
  return UNITY_END();
}
