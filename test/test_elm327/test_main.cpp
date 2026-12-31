// ELM327Manager with the real ELMduino library, against the simulated dongle and car.
#include <BluetoothSerial.h>
#include <Scenario.h>
#include <functional>

#include "../../src/ELM327Manager.h"

static BluetoothSerial serial;
static ELM327Manager manager;

void setUp() {}
void tearDown() {}

static void connectDongle() {
  serial.connect(BTAddress(String(sim::dongle.mac.c_str())));
  manager.checkOrInit(&serial);
}

static void readerTask(void *) {
  for (;;) manager.readAllData();
}

// Asks for some PIDs again and again, as the display does, while the reader task runs on the other core
static void request(const std::vector<managed_pids> &pids, uint32_t forMs) {
  static TaskHandle_t reader = NULL;
  if (reader == NULL) {
    delay(10000); // the slowest PIDs are not read in the first 10 s after boot
    xTaskCreatePinnedToCore(readerTask, "reader", 10000, NULL, 0, &reader, 0);
  }
  double end = sim::nowMs() + forMs;
  while (sim::nowMs() < end) {
    for (managed_pids pid : pids) manager.getDataForPID(pid, false);
    delay(25);
  }
}

static float readPid(managed_pids pid, uint32_t forMs = 1500) {
  request({pid}, forMs);
  return manager.getDataForPID(pid, false);
}

static void assertReads(managed_pids pid, float expected, float tolerance, int line) {
  UNITY_TEST_ASSERT_FLOAT_WITHIN(tolerance, expected, readPid(pid), line, manager.getNameForPID(pid));
}
#define ASSERT_READS(pid, expected, tolerance) assertReads(pid, expected, tolerance, __LINE__)

// ---------------------------------------------------------------- connection

void test_initializes_and_selects_the_engine_ecu() {
  boot([] {
    connectDongle();
    TEST_ASSERT_TRUE(manager.isInitialized());
    TEST_ASSERT_EQUAL(1, sim::dongle.count("ATSH7E0"));
  });
}

void test_is_not_initialized_if_the_dongle_is_silent() {
  boot([] {
    sim::dongle.answers = false;
    connectDongle();
    TEST_ASSERT_FALSE(manager.isInitialized());
  });
}

void test_initializes_when_the_dongle_starts_answering() {
  boot([] {
    sim::dongle.answers = false;
    connectDongle();
    TEST_ASSERT_FALSE(manager.isInitialized());
    sim::dongle.answers = true;
    manager.checkOrInit(&serial);
    TEST_ASSERT_TRUE(manager.isInitialized());
  });
}

void test_sends_nothing_before_initialization() {
  boot([] {
    serial.connect(BTAddress(String(sim::dongle.mac.c_str())));
    manager.getDataForPID(ENG_RPM, false);
    for (int i = 0; i < 100; i++) manager.readAllData();
    TEST_ASSERT_EQUAL(0, sim::dongle.received.size());
  });
}

// ---------------------------------------------------------------- PID values

void test_reads_every_pid() {
  boot([] {
    sim::car.batteryVoltage = 13.8;
    sim::car.commandedEgr = 40;
    sim::car.egrError = -25;
    sim::car.manifoldPressure = 180;
    sim::car.dpfDirtLevel = 57;
    sim::car.dpfKmSinceRegeneration = 412;
    sim::car.dpfRegeneration = 60;
    sim::car.coolantTemp = 88;
    sim::car.oilTemp = 101;
    sim::car.engineLoad = 73;
    sim::car.rpm = 2350;
    connectDongle();
    ASSERT_READS(BATTERY_VOLTAGE, 13.8, 0.01);
    ASSERT_READS(COMMANDEDEGR, 40, 0.5);
    ASSERT_READS(EGRERROR, -25, 0.5);
    ASSERT_READS(MANIFOLDPRESSURE, 0.8, 0.001); // relative to 1 bar
    ASSERT_READS(DPF_DIRT_LEVEL, 57, 0);
    ASSERT_READS(DPF_KMS_SINCE, 412, 0);
    ASSERT_READS(DPF_REGEN_STATUS, 60, 1);
    ASSERT_READS(ENG_COOLANT_TEMP, 88, 0);
    ASSERT_READS(OIL_TEMP, 101, 0);
    ASSERT_READS(CAT_TEMP_B1S1, 310, 0.1);
    ASSERT_READS(CAT_TEMP_B1S2, 320, 0.1);
    ASSERT_READS(CAT_TEMP_B2S1, 330, 0.1);
    ASSERT_READS(CAT_TEMP_B2S2, 340, 0.1);
    ASSERT_READS(ENG_LOAD, 73, 0.5);
    ASSERT_READS(ENG_RPM, 2350, 0);
  });
}

void test_reads_extreme_values() {
  boot([] {
    sim::car.coolantTemp = -30;
    sim::car.manifoldPressure = 0;
    sim::car.egrError = -100;
    sim::car.rpm = 6500;
    sim::car.dpfKmSinceRegeneration = 70000;
    connectDongle();
    ASSERT_READS(ENG_COOLANT_TEMP, -30, 0);
    ASSERT_READS(EGRERROR, -100, 0.1);
    ASSERT_READS(ENG_RPM, 6500, 0);
    ASSERT_READS(DPF_KMS_SINCE, 70000, 0);
  });
}

void test_a_pid_without_answer_has_no_value_and_recovers() {
  boot([] {
    sim::car.oilTemp = 90;
    connectDongle();
    TEST_ASSERT_EQUAL_FLOAT(90, readPid(OIL_TEMP));
    sim::car.failing = {"015C"};
    TEST_ASSERT_FLOAT_IS_NAN(readPid(OIL_TEMP, 3500));
    sim::car.failing.clear();
    TEST_ASSERT_EQUAL_FLOAT(90, readPid(OIL_TEMP, 2500));
  });
}

void test_a_real_reading_of_minus_one_is_not_a_missing_value() {
  boot([] {
    sim::car.coolantTemp = -1;
    connectDongle();
    TEST_ASSERT_EQUAL_FLOAT(-1, readPid(ENG_COOLANT_TEMP));
    sim::car.failing = {"0105"};
    TEST_ASSERT_FLOAT_IS_NAN(readPid(ENG_COOLANT_TEMP, 3500));
  });
}

void test_one_failed_read_keeps_the_last_value() {
  boot([] {
    sim::car.rpm = 850;
    connectDongle();
    TEST_ASSERT_EQUAL_FLOAT(850, readPid(ENG_RPM));
    sim::car.failing = {"010C"};
    double since = sim::nowMs();
    while (sim::dongle.count("010C", since) == 0) request({ENG_RPM}, 25);
    sim::car.failing.clear();
    for (int i = 0; i < 60; i++) TEST_ASSERT_EQUAL_FLOAT(850, readPid(ENG_RPM, 50));
  });
}

void test_read_soon_skips_the_delay_of_the_pid() {
  boot([] {
    connectDongle();
    readPid(DPF_KMS_SINCE); // read every 10 seconds
    unsigned long firstReadMs = manager.getLastValueMsForPID(DPF_KMS_SINCE);
    sim::car.dpfKmSinceRegeneration = 0;
    TEST_ASSERT_EQUAL_FLOAT(123, readPid(DPF_KMS_SINCE, 2000));
    TEST_ASSERT_EQUAL(firstReadMs, manager.getLastValueMsForPID(DPF_KMS_SINCE));
    manager.readSoon(DPF_KMS_SINCE);
    TEST_ASSERT_EQUAL_FLOAT(0, readPid(DPF_KMS_SINCE, 2000));
    TEST_ASSERT_TRUE(manager.getLastValueMsForPID(DPF_KMS_SINCE) > firstReadMs);
  });
}

// ---------------------------------------------------------------- polling

void test_polls_only_the_pids_in_use() {
  boot([] {
    connectDongle();
    readPid(ENG_RPM, 6000); // longer than READ_ELM327_DATA_GET_LIMIT_MS
    double start = sim::nowMs();
    readPid(ENG_RPM, 5000);
    TEST_ASSERT_GREATER_THAN(5, sim::dongle.count("010C", start));
    TEST_ASSERT_EQUAL(sim::dongle.count("", start), sim::dongle.count("010C", start));
  });
}

void test_polls_again_only_after_the_minimum_delay() {
  boot([] {
    connectDongle();
    readPid(DPF_DIRT_LEVEL, 1000); // minimum delay: 10 s
    double start = sim::nowMs();
    readPid(DPF_DIRT_LEVEL, 60000);
    TEST_ASSERT_INT_WITHIN(1, 6, sim::dongle.count("223275", start));
  });
}

void test_takes_turns_among_the_pids_in_use() {
  boot([] {
    connectDongle();
    request({COMMANDEDEGR, EGRERROR}, 1000);
    double start = sim::nowMs();
    request({COMMANDEDEGR, EGRERROR}, 10000);
    TEST_ASSERT_GREATER_THAN(20, sim::dongle.count("012C", start));
    TEST_ASSERT_INT_WITHIN(1, sim::dongle.count("012C", start), sim::dongle.count("012D", start));
  });
}

// ---------------------------------------------------------------- trouble codes

static void assertReadsCodes(const std::vector<std::string> &codes) {
  sim::car.dtcs = codes;
  connectDongle();
  manager.readDTCCodes();
  std::string expected, actual;
  for (auto &code : codes) expected += code + " ";
  for (int i = 0; i < manager.getDTCCount(); i++) actual += std::string(manager.getDTCCode(i)) + " ";
  TEST_ASSERT_EQUAL_STRING(expected.c_str(), actual.c_str());
  TEST_ASSERT_EQUAL(codes.size(), manager.getDTCCount());
}

void test_reads_no_codes() { boot([] { assertReadsCodes({}); }); }
void test_reads_one_code() { boot([] { assertReadsCodes({"P0301"}); }); }
void test_reads_codes_of_every_system() {
  for (std::string code : {"P0420", "P1234", "P2BAD", "P3FFF", "C0035", "C1ABC", "B0001", "B3FED", "U0100", "U3FFF"})
    boot([code] { assertReadsCodes({code}); });
}

static const char *const MANY_CODES[] = {"P0301", "P0420", "P0171", "P0299", "C0035", "B0001", "U0100", "P2002",
                                         "P0401", "P0101", "P0087", "P0380", "P0670", "P1901", "U0121", "P242F"};
static void assertReadsFirstCodes(int count) {
  assertReadsCodes(std::vector<std::string>(MANY_CODES, MANY_CODES + count));
}
void test_reads_two_codes() {
  boot([] { assertReadsFirstCodes(2); });
}
void test_reads_three_codes() {
  boot([] { assertReadsFirstCodes(3); });
}
void test_reads_sixteen_codes() {
  boot([] { assertReadsFirstCodes(16); });
}

void test_more_codes_than_fit_are_cut() {
  boot([] {
    for (int i = 0; i < 40; i++) sim::car.dtcs.push_back(MANY_CODES[i % 16]);
    connectDongle();
    manager.readDTCCodes();
    TEST_ASSERT_EQUAL(DTC_MAX_CODES, manager.getDTCCount());
    TEST_ASSERT_EQUAL_STRING("P0301", manager.getDTCCode(0));
    TEST_ASSERT_EQUAL_STRING("P242F", manager.getDTCCode(DTC_MAX_CODES - 1));
  });
}

void test_a_failed_read_keeps_the_codes_and_is_repeated_soon() {
  boot([] {
    assertReadsCodes({"P0301"});
    sim::car.failing = {"03"};
    manager.readDTCCodes();
    TEST_ASSERT_EQUAL(1, manager.getDTCCount());
    TEST_ASSERT_EQUAL_STRING("P0301", manager.getDTCCode(0));
    TEST_ASSERT_FALSE(manager.isDtcReadDue());
    delay(11000);
    TEST_ASSERT_TRUE(manager.isDtcReadDue());
  });
}

void test_codes_are_not_due_while_a_pid_is_awaited() {
  boot([] {
    connectDongle();
    manager.readAllData(); // sends the first query
    TEST_ASSERT_FALSE(manager.isDtcReadDue());
  });
}

void test_code_index_out_of_range_is_empty() {
  boot([] {
    TEST_ASSERT_EQUAL_STRING("", manager.getDTCCode(-1));
    TEST_ASSERT_EQUAL_STRING("", manager.getDTCCode(DTC_MAX_CODES));
  });
}

void test_codes_are_due_at_once_then_after_the_interval() {
  boot([] {
    connectDongle();
    TEST_ASSERT_TRUE(manager.isDtcReadDue());
    manager.readDTCCodes();
    TEST_ASSERT_FALSE(manager.isDtcReadDue());
    delay(299000);
    TEST_ASSERT_FALSE(manager.isDtcReadDue());
    delay(2000);
    TEST_ASSERT_TRUE(manager.isDtcReadDue());
  });
}

void test_reset_forgets_the_codes() {
  boot([] {
    assertReadsCodes({"P0301"});
    manager.resetInitState();
    TEST_ASSERT_EQUAL(0, manager.getDTCCount());
    TEST_ASSERT_TRUE(manager.isDtcReadDue());
  });
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_initializes_and_selects_the_engine_ecu);
  RUN_TEST(test_is_not_initialized_if_the_dongle_is_silent);
  RUN_TEST(test_initializes_when_the_dongle_starts_answering);
  RUN_TEST(test_sends_nothing_before_initialization);
  RUN_TEST(test_reads_every_pid);
  RUN_TEST(test_reads_extreme_values);
  RUN_TEST(test_a_pid_without_answer_has_no_value_and_recovers);
  RUN_TEST(test_a_real_reading_of_minus_one_is_not_a_missing_value);
  RUN_TEST(test_one_failed_read_keeps_the_last_value);
  RUN_TEST(test_read_soon_skips_the_delay_of_the_pid);
  RUN_TEST(test_polls_only_the_pids_in_use);
  RUN_TEST(test_polls_again_only_after_the_minimum_delay);
  RUN_TEST(test_takes_turns_among_the_pids_in_use);
  RUN_TEST(test_reads_no_codes);
  RUN_TEST(test_reads_one_code);
  RUN_TEST(test_reads_codes_of_every_system);
  RUN_TEST(test_reads_two_codes);
  RUN_TEST(test_reads_three_codes);
  RUN_TEST(test_reads_sixteen_codes);
  RUN_TEST(test_more_codes_than_fit_are_cut);
  RUN_TEST(test_a_failed_read_keeps_the_codes_and_is_repeated_soon);
  RUN_TEST(test_codes_are_not_due_while_a_pid_is_awaited);
  RUN_TEST(test_code_index_out_of_range_is_empty);
  RUN_TEST(test_codes_are_due_at_once_then_after_the_interval);
  RUN_TEST(test_reset_forgets_the_codes);
  return UNITY_END();
}
