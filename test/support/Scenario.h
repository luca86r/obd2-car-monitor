// Runs firmware code in a child process, so every test starts from a freshly booted device: globals included.
#pragma once

#include <csignal>
#include <cstdio>
#include <functional>
#include <string>
#include <sys/wait.h>
#include <unistd.h>
#include <unity.h>

#include <DeviceSim.h>

#ifdef COVERAGE
extern "C" void __gcov_dump(void);
#endif

// Flash memory that survives from one boot to the next. Erased at the end of the test.
class FlashChip {
public:
  FlashChip() {
    char name[] = "/tmp/obd2-flash-XXXXXX";
    close(mkstemp(name));
    path = name;
  }
  ~FlashChip() { unlink(path.c_str()); }
  std::string path;
};

struct Outcome {
  bool passed = false;
  int line = 0;
  std::string message;
};

inline Outcome runIsolated(const std::function<void()> &scenario, const std::string &flashPath) {
  const int REAL_SECONDS_LIMIT = 30;
  int output[2];
  if (pipe(output) != 0) return {false, 0, "pipe() failed"};
  fflush(stdout);

  pid_t child = fork();
  if (child == 0) {
    dup2(output[1], STDOUT_FILENO);
    close(output[0]);
    alarm(REAL_SECONDS_LIMIT);
    sim::powerOn(flashPath);
    Unity.CurrentTestFailed = 0;
    if (TEST_PROTECT()) scenario();
    fflush(stdout);
#ifdef COVERAGE
    __gcov_dump(); // _exit() would lose the counters
#endif
    _exit(Unity.CurrentTestFailed ? 1 : 0);
  }

  close(output[1]);
  std::string text;
  char buffer[512];
  for (ssize_t n; (n = read(output[0], buffer, sizeof(buffer))) > 0;) text.append(buffer, n);
  close(output[0]);
  int status = 0;
  waitpid(child, &status, 0);

  Outcome outcome;
  if (WIFSIGNALED(status)) {
    int signal = WTERMSIG(status);
    outcome.message = signal == SIGALRM ? "the firmware hung" : "the firmware crashed, signal " + std::to_string(signal);
    return outcome;
  }
  outcome.passed = WEXITSTATUS(status) == 0;
  if (!outcome.passed) {
    // Unity printed "file:line:test:FAIL: message"
    size_t fail = text.find(":FAIL");
    size_t colon = text.find(':');
    if (colon != std::string::npos) outcome.line = atoi(text.c_str() + colon + 1);
    outcome.message = fail == std::string::npos ? text : text.substr(std::min(text.size(), fail + 7));
    while (!outcome.message.empty() && outcome.message.back() == '\n') outcome.message.pop_back();
  }
  return outcome;
}

// Boots the device and runs the scenario. Call it again with the same chip to power-cycle.
inline void boot(FlashChip &chip, const std::function<void()> &scenario) {
  Outcome outcome = runIsolated(scenario, chip.path);
  if (!outcome.passed) UNITY_TEST_FAIL(outcome.line, outcome.message.c_str());
}

inline void boot(const std::function<void()> &scenario) {
  FlashChip chip;
  boot(chip, scenario);
}

// For a scenario that describes the right behaviour, which the firmware does not have yet. It is reported as
// ignored; once the bug is fixed it fails, as a reminder to turn it into a normal test.
inline void knownBug(const char *description, const std::function<void()> &scenario) {
  FlashChip chip;
  Outcome outcome = runIsolated(scenario, chip.path);
  if (outcome.passed) TEST_FAIL_MESSAGE("this known bug is fixed: replace knownBug() with boot()");
  std::string message = std::string("KNOWN BUG: ") + description + " [line " + std::to_string(outcome.line) + ": " +
                        outcome.message + "]";
  TEST_IGNORE_MESSAGE(message.c_str());
}
