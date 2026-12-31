// The whole firmware, driven like a user would: the button is pressed, the car changes, the screen is read.
#include <Arduino.h>
#include <Scenario.h>
#include <Screen.h>

void setup();
void loop();

const uint8_t BUTTON_PIN = 13;

void setUp() {}
void tearDown() {}

// ---------------------------------------------------------------- driving the device

static void runFor(uint32_t ms) {
  double end = sim::nowMs() + ms;
  while (sim::nowMs() < end) loop();
}

// Runs until the condition is true; false if it does not happen in time
static bool runUntil(const std::function<bool()> &condition, uint32_t limitMs) {
  double end = sim::nowMs() + limitMs;
  while (!condition()) {
    if (sim::nowMs() >= end) return false;
    loop();
  }
  return true;
}
#define ASSERT_WITHIN_MS(limitMs, ...) \
  TEST_ASSERT_TRUE_MESSAGE(runUntil([&] { return __VA_ARGS__; }, limitMs), "did not happen in " #limitMs " ms: " #__VA_ARGS__)

static void press(uint32_t ms) {
  sim::setPin(BUTTON_PIN, LOW);
  runFor(ms);
  sim::setPin(BUTTON_PIN, HIGH);
}
static void click() { press(120); runFor(700); }
static void doubleClick() { press(120); runFor(120); press(120); runFor(700); }
static void longPress() { press(1200); runFor(300); }

static bool loading() { return screenShows("Initializing..."); }

// Boots next to the car and waits for the first reading
static void start() {
  setup();
  ASSERT_WITHIN_MS(60000, !loading() && sim::panel.frames > 0 && sim::liveTasks() == 1);
  runFor(1500);
}

static const char *const SCREENS[] = {"Battery", "Cmd EGR", "EGR Error", "Manifold", "DPF level", "DPF last", "DPF Regen.",
                                      "ECT", "Oil", "Catalyst", "Load", "RPM", "DTC"};
const int SCREEN_COUNT = sizeof(SCREENS) / sizeof(SCREENS[0]);

static void goTo(const std::string &screen) {
  for (int i = 0; i < SCREEN_COUNT && !screenShows(screen); i++) click();
  TEST_ASSERT_TRUE_MESSAGE(screenShows(screen), screen.c_str());
}
static bool loopMode() { return iconShows("L"); }
static bool autoMode() { return iconShows("A"); }
static bool dtcWarning() { return sim::panel.pixel(0, 10) && sim::panel.pixel(5, 0) && sim::panel.pixel(10, 10); }
static bool cleaning() { return screenShows("CLEANING!", 2) || screenShows("CLEANING!", 2, true); }

// ---------------------------------------------------------------- connection

void test_first_boot_discovers_the_dongle_by_name() {
  boot([] {
    sim::otherBluetoothDevices = {{"Car stereo", "11:11:11:11:11:11"}, {"vLinker", "22:22:22:22:22:22"}};
    start();
    TEST_ASSERT_EQUAL(1, sim::discoveries);
    TEST_ASSERT_EQUAL_STRING(sim::dongle.mac.c_str(), sim::flash.values["Bluetooth/MACAddress"].c_str());
    ASSERT_SHOWS("Battery");
    ASSERT_SHOWS("12.60v", 3);
  });
}

void test_shows_the_loading_screen_until_the_dongle_appears() {
  boot([] {
    sim::dongle.inRange = false;
    setup();
    runFor(40000);
    TEST_ASSERT_TRUE(loading());
    sim::dongle.inRange = true;
    ASSERT_WITHIN_MS(60000, screenShows("12.60v", 3));
  });
}

void test_next_boots_connect_without_discovery() {
  FlashChip flash;
  boot(flash, [] { start(); });
  boot(flash, [] {
    start();
    TEST_ASSERT_EQUAL(0, sim::discoveries);
    ASSERT_SHOWS("12.60v", 3);
  });
}

void test_a_replaced_dongle_is_discovered_again() {
  FlashChip flash;
  boot(flash, [] { start(); });
  boot(flash, [] {
    sim::dongle.mac = "99:88:77:66:55:44";
    start();
    TEST_ASSERT_EQUAL_STRING("99:88:77:66:55:44", sim::flash.values["Bluetooth/MACAddress"].c_str());
  });
}

void test_reconnects_when_the_link_is_lost() {
  boot([] {
    start();
    goTo("ECT");
    for (int i = 0; i < 3; i++) {
      sim::dongle.dropLink();
      ASSERT_WITHIN_MS(10000, loading());
      sim::dongle.inRange = true;
      sim::car.coolantTemp = 70 + i;
      ASSERT_WITHIN_MS(60000, screenShows(std::to_string(70 + i) + "C", 3));
      TEST_ASSERT_EQUAL(1, sim::liveTasks());
    }
  });
}

void test_two_tasks_never_draw_at_once() {
  boot([] {
    start();
    sim::dongle.dropLink();
    runFor(8000);
    sim::dongle.inRange = true;
    ASSERT_WITHIN_MS(60000, screenShows("Battery"));
    runFor(2000);
    TEST_ASSERT_EQUAL(0, sim::panel.conflicts);
  });
}

// ---------------------------------------------------------------- manual mode

void test_click_goes_through_every_screen_then_loop_mode() {
  boot([] {
    start();
    for (int i = 0; i < SCREEN_COUNT; i++) {
      TEST_ASSERT_TRUE_MESSAGE(screenShows(SCREENS[i]), SCREENS[i]);
      TEST_ASSERT_FALSE(loopMode());
      click();
    }
    TEST_ASSERT_TRUE(loopMode());
    ASSERT_SHOWS("DTC");
    click();
    TEST_ASSERT_FALSE(loopMode());
    ASSERT_SHOWS("Battery");
  });
}

void test_double_click_goes_back() {
  boot([] {
    start();
    for (int i = SCREEN_COUNT - 2; i >= 0; i--) { // from Battery back to RPM: the DTC screen is skipped
      doubleClick();
      TEST_ASSERT_TRUE_MESSAGE(screenShows(SCREENS[i]), SCREENS[i]);
    }
    goTo("DTC");
    doubleClick();
    ASSERT_SHOWS("RPM");
  });
}

void test_every_screen_shows_the_value_of_the_car() {
  boot([] {
    sim::car.rpm = 2350;
    sim::car.commandedEgr = 40;
    sim::car.manifoldPressure = 180;
    sim::car.dpfDirtLevel = 57;
    sim::car.coolantTemp = 88;
    sim::car.oilTemp = 101;
    start();
    const std::pair<const char *, const char *> expected[] = {
        {"Battery", "12.60v"}, {"Cmd EGR", "40.00%"}, {"EGR Error", "0.00%"}, {"DPF level", "57%"}, {"DPF last", "123km"},
        {"DPF Regen.", "0%"}, {"ECT", "88C"}, {"Oil", "101C"}, {"RPM", "2350"}};
    for (auto &screen : expected) {
      goTo(screen.first);
      std::string value = screen.second;
      TEST_ASSERT_TRUE_MESSAGE(runUntil([&] { return screenShows(value, 3); }, 12000), screen.first);
    }
    goTo("Manifold");
    ASSERT_WITHIN_MS(2000, screenShows("0.80"));
    goTo("Catalyst");
    ASSERT_WITHIN_MS(5000, screenShows("310C") && screenShows("320C") && screenShows("330C") && screenShows("340C"));
  });
}

void test_the_value_follows_the_car() {
  boot([] {
    sim::car.rpm = 800;
    start();
    goTo("RPM");
    for (int rpm : {800, 1500, 3000, 900}) {
      sim::car.rpm = rpm;
      ASSERT_WITHIN_MS(2000, screenShows(std::to_string(rpm), 3));
    }
    sim::car.failing = {"010C"};
    ASSERT_WITHIN_MS(2000, screenShows("-", 3) && !screenShows("900", 3));
  });
}

// ---------------------------------------------------------------- loop mode

static void enterLoopMode() {
  goTo("DTC");
  click();
  TEST_ASSERT_TRUE(loopMode());
}

void test_loop_mode_rotates_every_five_seconds() {
  boot([] {
    start();
    enterLoopMode();
    for (int i = 0; i < SCREEN_COUNT; i++) {
      const char *screen = SCREENS[i];
      ASSERT_WITHIN_MS(6000, screenShows(screen));
      double shownAt = sim::nowMs();
      TEST_ASSERT_TRUE(loopMode());
      if (i + 1 < SCREEN_COUNT) {
        const char *next = SCREENS[i + 1];
        ASSERT_WITHIN_MS(6000, screenShows(next));
        TEST_ASSERT_FLOAT_WITHIN(400, 5000, sim::nowMs() - shownAt);
      }
    }
    ASSERT_WITHIN_MS(6000, screenShows("Battery"));
  });
}

void test_loop_mode_does_not_write_to_flash() {
  boot([] {
    start();
    enterLoopMode();
    runFor(1000);
    sim::flash.writes.clear();
    runFor(30000);
    TEST_ASSERT_EQUAL(0, sim::flash.writes["OBD2CarMonitor/ShowedPid"]);
  });
}

// ---------------------------------------------------------------- automatic mode

static void startAuto(const std::string &manualScreen) {
  start();
  goTo(manualScreen);
  longPress();
  TEST_ASSERT_TRUE(autoMode());
}

void test_long_press_toggles_automatic_mode() {
  boot([] {
    startAuto("Oil");
    longPress();
    TEST_ASSERT_FALSE(autoMode());
    ASSERT_SHOWS("Oil");
  });
}

void test_click_leaves_automatic_mode() {
  boot([] {
    startAuto("Oil");
    click();
    TEST_ASSERT_FALSE(autoMode());
    ASSERT_SHOWS("Catalyst");
  });
}

void test_auto_shows_the_battery_with_the_engine_off() {
  boot([] {
    startAuto("Oil");
    runFor(60000);
    ASSERT_SHOWS("Battery");
  });
}

void test_auto_shows_the_battery_for_the_first_thirty_seconds() {
  FlashChip flash;
  boot(flash, [] { startAuto("Oil"); });
  boot(flash, [] {
    sim::car.rpm = 850;
    start();
    TEST_ASSERT_TRUE(sim::nowMs() < 25000);
    ASSERT_SHOWS("Battery");
    runFor(28000 - sim::nowMs());
    ASSERT_SHOWS("Battery");
    ASSERT_WITHIN_MS(6000, screenShows("Oil"));
  });
}

void test_auto_shows_the_coolant_until_it_is_warm() {
  boot([] {
    sim::car.rpm = 850;
    sim::car.coolantTemp = 40;
    startAuto("Oil");
    ASSERT_WITHIN_MS(40000, screenShows("40C", 3));
    sim::car.coolantTemp = 64;
    ASSERT_WITHIN_MS(3000, screenShows("64C", 3));
    sim::car.coolantTemp = 65;
    ASSERT_WITHIN_MS(3000, screenShows("Oil"));
  });
}

void test_auto_shows_a_clogged_filter() {
  boot([] {
    sim::car.rpm = 850;
    sim::car.dpfDirtLevel = 79;
    startAuto("Oil");
    runFor(45000);
    ASSERT_SHOWS("Oil");
    sim::car.dpfDirtLevel = 80;
    ASSERT_WITHIN_MS(12000, screenShows("80%", 3));
  });
}

void test_auto_shows_the_egr_error_when_the_engine_stops() {
  boot([] {
    sim::car.rpm = 850;
    startAuto("Oil");
    runFor(45000);
    ASSERT_SHOWS("Oil");
    sim::car.rpm = 0;
    ASSERT_WITHIN_MS(2000, screenShows("EGR Error"));
    runFor(9000);
    ASSERT_SHOWS("EGR Error");
    ASSERT_WITHIN_MS(2000, screenShows("Battery"));
    sim::car.rpm = 850;
    ASSERT_WITHIN_MS(2000, screenShows("Oil"));
  });
}

void test_auto_survives_a_missed_rpm_reading() {
  boot([] {
    sim::car.rpm = 850;
    startAuto("Oil");
    runFor(45000);
    sim::car.failing = {"010C"};
    double since = sim::nowMs();
    ASSERT_WITHIN_MS(3000, sim::dongle.count("010C", since) == 1);
    sim::car.failing.clear();
    bool alwaysOil = !runUntil([] { return !screenShows("Oil"); }, 3000);
    TEST_ASSERT_TRUE(alwaysOil);
  });
}

void test_auto_with_the_ignition_off_shows_the_battery() {
  boot([] {
    sim::car.rpm = 850;
    startAuto("Oil");
    runFor(45000);
    sim::car.ecuOn = false; // the dongle stays powered, the ECU stops answering
    ASSERT_WITHIN_MS(5000, screenShows("EGR Error"));
    ASSERT_WITHIN_MS(15000, screenShows("Battery") && screenShows("12.60v", 3));
  });
}

// ---------------------------------------------------------------- DPF regeneration

void test_regeneration_takes_over_every_mode_then_gives_back() {
  for (int mode = 0; mode < 3; mode++)
    boot([mode] {
      sim::car.rpm = 1800;
      if (mode == 0) { start(); goTo("Oil"); }
      if (mode == 1) { start(); enterLoopMode(); }
      if (mode == 2) startAuto("Oil");
      runFor(40000);
      sim::car.dpfRegeneration = 45;
      ASSERT_WITHIN_MS(20000, cleaning());
      ASSERT_WITHIN_MS(15000, !cleaning());
      ASSERT_SHOWS("DPF Regen.");
      ASSERT_WITHIN_MS(10000, cleaning());
      sim::car.dpfRegeneration = 0;
      ASSERT_WITHIN_MS(8000, !cleaning() && !screenShows("DPF Regen."));
      runFor(1000);
      TEST_ASSERT_FALSE(cleaning());
      TEST_ASSERT_EQUAL(mode == 1, loopMode());
      TEST_ASSERT_EQUAL(mode == 2, autoMode());
      if (mode != 1) ASSERT_SHOWS("Oil");
    });
}

void test_one_missed_reading_does_not_end_the_regeneration() {
  boot([] {
    sim::car.dpfRegeneration = 45;
    start();
    ASSERT_WITHIN_MS(20000, cleaning());
    sim::car.failing = {"223274"};
    double since = sim::nowMs();
    ASSERT_WITHIN_MS(6000, sim::dongle.count("223274", since) == 1);
    sim::car.failing.clear();
    bool alwaysShown = !runUntil([] { return !cleaning() && !screenShows("DPF Regen."); }, 6000);
    TEST_ASSERT_TRUE(alwaysShown);
  });
}

// ---------------------------------------------------------------- trouble codes

void test_no_codes() {
  boot([] {
    start();
    TEST_ASSERT_FALSE(dtcWarning());
    goTo("DTC");
    ASSERT_SHOWS("No DTC", 2);
  });
}

void test_a_code_is_reported_soon_after_connecting() {
  for (bool abortsOnInput : {true, false}) // the two ways in which a dongle may react to overlapping commands
    boot([abortsOnInput] {
      sim::dongle.abortsOnInput = abortsOnInput;
      sim::car.dtcs = {"P0301"};
      start();
      ASSERT_WITHIN_MS(3000, dtcWarning());
      goTo("DTC");
      ASSERT_SHOWS("P0301", 2);
    });
}

void test_reading_the_codes_does_not_disturb_the_pids() {
  boot([] {
    sim::dongle.abortsOnInput = false;
    start();
    goTo("EGR Error"); // read without pauses
    bool alwaysThere = !runUntil([] { return !screenShows("0.00%", 3); }, 620000);
    TEST_ASSERT_TRUE(alwaysThere);
    TEST_ASSERT_EQUAL(3, sim::dongle.count("03"));
  });
}

void test_a_failed_read_of_the_codes_is_repeated() {
  boot([] {
    sim::car.dtcs = {"P0301"};
    sim::car.failing = {"03"};
    start();
    runFor(15000);
    TEST_ASSERT_FALSE(dtcWarning());
    sim::car.failing.clear();
    ASSERT_WITHIN_MS(11000, dtcWarning());
  });
}

void test_cleared_codes_disappear() {
  boot([] {
    sim::car.dtcs = {"P0301", "P0420"};
    start();
    ASSERT_WITHIN_MS(3000, dtcWarning());
    sim::car.dtcs.clear();
    ASSERT_WITHIN_MS(301000, !dtcWarning());
    goTo("DTC");
    ASSERT_SHOWS("No DTC", 2);
  });
}

void test_a_new_code_is_reported_within_five_minutes() {
  boot([] {
    start();
    runFor(20000);
    sim::car.dtcs = {"P0420"};
    ASSERT_WITHIN_MS(320000, dtcWarning());
    TEST_ASSERT_FALSE(screenShows("DTC"));
    goTo("DTC");
    TEST_ASSERT_FALSE(dtcWarning());
    ASSERT_SHOWS("DTC: 1");
    ASSERT_SHOWS("P0420", 2);
    ASSERT_SHOWS("1/1");
  });
}

void test_click_scrolls_the_codes() {
  boot([] {
    sim::car.dtcs = {"P0301", "P0420", "U0100"};
    start();
    ASSERT_WITHIN_MS(3000, dtcWarning());
    goTo("DTC");
    const char *const codes[] = {"P0301", "P0420", "U0100"};
    for (const char *code : codes) {
      TEST_ASSERT_TRUE_MESSAGE(screenShows(code, 2), code);
      TEST_ASSERT_FALSE(loopMode());
      click();
    }
    TEST_ASSERT_TRUE(loopMode());
  });
}

// ---------------------------------------------------------------- memory

static void assertRestored(const char *screen, bool loop, bool automatic) {
  start();
  TEST_ASSERT_EQUAL(loop, loopMode());
  TEST_ASSERT_EQUAL(automatic, autoMode());
  if (screen) TEST_ASSERT_TRUE_MESSAGE(screenShows(screen), screen);
}

void test_the_screen_survives_a_power_cycle() {
  for (const char *screen : {"Oil", "Catalyst", "RPM", "DTC"}) {
    FlashChip flash;
    boot(flash, [screen] { start(); goTo(screen); });
    boot(flash, [screen] { assertRestored(screen, false, false); });
  }
}

void test_the_mode_survives_a_power_cycle() {
  FlashChip loopFlash;
  boot(loopFlash, [] { start(); enterLoopMode(); });
  boot(loopFlash, [] { assertRestored(nullptr, true, false); });
  FlashChip autoFlash;
  boot(autoFlash, [] { startAuto("Oil"); });
  boot(autoFlash, [] { assertRestored("Battery", false, true); });
}

void test_an_invalid_saved_screen_is_ignored() {
  for (const char *saved : {"42", "16", "-1"})
    boot([saved] {
      sim::flash.values["OBD2CarMonitor/ShowedPid"] = saved;
      start();
      ASSERT_SHOWS("Battery");
    });
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_first_boot_discovers_the_dongle_by_name);
  RUN_TEST(test_shows_the_loading_screen_until_the_dongle_appears);
  RUN_TEST(test_next_boots_connect_without_discovery);
  RUN_TEST(test_a_replaced_dongle_is_discovered_again);
  RUN_TEST(test_reconnects_when_the_link_is_lost);
  RUN_TEST(test_two_tasks_never_draw_at_once);
  RUN_TEST(test_click_goes_through_every_screen_then_loop_mode);
  RUN_TEST(test_double_click_goes_back);
  RUN_TEST(test_every_screen_shows_the_value_of_the_car);
  RUN_TEST(test_the_value_follows_the_car);
  RUN_TEST(test_loop_mode_rotates_every_five_seconds);
  RUN_TEST(test_loop_mode_does_not_write_to_flash);
  RUN_TEST(test_long_press_toggles_automatic_mode);
  RUN_TEST(test_click_leaves_automatic_mode);
  RUN_TEST(test_auto_shows_the_battery_with_the_engine_off);
  RUN_TEST(test_auto_shows_the_battery_for_the_first_thirty_seconds);
  RUN_TEST(test_auto_shows_the_coolant_until_it_is_warm);
  RUN_TEST(test_auto_shows_a_clogged_filter);
  RUN_TEST(test_auto_shows_the_egr_error_when_the_engine_stops);
  RUN_TEST(test_auto_survives_a_missed_rpm_reading);
  RUN_TEST(test_auto_with_the_ignition_off_shows_the_battery);
  RUN_TEST(test_regeneration_takes_over_every_mode_then_gives_back);
  RUN_TEST(test_one_missed_reading_does_not_end_the_regeneration);
  RUN_TEST(test_no_codes);
  RUN_TEST(test_a_code_is_reported_soon_after_connecting);
  RUN_TEST(test_reading_the_codes_does_not_disturb_the_pids);
  RUN_TEST(test_a_failed_read_of_the_codes_is_repeated);
  RUN_TEST(test_cleared_codes_disappear);
  RUN_TEST(test_a_new_code_is_reported_within_five_minutes);
  RUN_TEST(test_click_scrolls_the_codes);
  RUN_TEST(test_the_screen_survives_a_power_cycle);
  RUN_TEST(test_the_mode_survives_a_power_cycle);
  RUN_TEST(test_an_invalid_saved_screen_is_ignored);
  return UNITY_END();
}
