// Controls for the simulated world around the firmware: time, tasks, car, dongle, panel, button, flash.
//
// The firmware's FreeRTOS tasks run as threads, but only one at a time and in a repeatable order. The clock is
// virtual: it advances with the work done and jumps ahead when every task is asleep. Firmware sources are built
// with -fsanitize-coverage=trace-pc, which calls into the scheduler at every branch: this is what lets it take
// turns even inside a loop that calls nothing.
#pragma once

#include <cstdint>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace sim {

struct Car {
  bool ecuOn = true; // false: the ECU does not answer
  float batteryVoltage = 12.6;
  float commandedEgr = 0;       // %
  float egrError = 0;           // %
  float manifoldPressure = 100; // kPa, absolute
  float dpfDirtLevel = 20;      // %
  int dpfKmSinceRegeneration = 123;
  float dpfRegeneration = 0; // %, 0 when not regenerating
  int coolantTemp = 90;
  int oilTemp = 95;
  float catalystTemp[2][2] = {{310, 320}, {330, 340}}; // [bank][sensor]
  float engineLoad = 30;                               // %
  int rpm = 0;
  std::vector<std::string> dtcs;  // for example "P0301"
  std::set<std::string> failing;  // requests answered with NO DATA, for example "010C"
};
extern Car car;

struct Command {
  double ms;
  std::string text;
};

struct Dongle {
  std::string name = "vLinker MC-Android";
  std::string mac = "aa:bb:cc:dd:ee:ff";
  bool inRange = true;
  bool answers = true;       // false: connected but silent
  // What a new command does while the previous one is pending: true aborts it with "STOPPED", as the ELM327
  // datasheet describes; false queues it.
  bool abortsOnInput = true;
  std::vector<Command> received;

  int count(const std::string &prefix, double sinceMs = 0) const;
  void dropLink(); // the dongle goes out of range
};
extern Dongle dongle;
extern std::vector<std::pair<std::string, std::string>> otherBluetoothDevices; // name, mac
extern int discoveries;

const int PANEL_WIDTH = 128;
const int PANEL_HEIGHT = 64;

struct Panel {
  uint8_t memory[PANEL_WIDTH * PANEL_HEIGHT / 8] = {0};
  int frames = 0;
  int conflicts = 0; // times that a task drew while another was halfway through a frame
  bool pixel(int x, int y) const { return memory[x + (y / 8) * PANEL_WIDTH] & (1 << (y % 8)); }
};
extern Panel panel;

void setPin(uint8_t pin, int value);

double nowMs();

// Test code is instrumented like the firmware: while one of these exists it takes no virtual time
struct ClockStopped {
  ClockStopped();
  ~ClockStopped();
};
int liveTasks(); // tasks created by the firmware and not deleted

struct Flash {
  std::map<std::string, std::string> values; // "namespace/key" -> value
  std::map<std::string, int> writes;         // writes that changed the stored value, in this boot
};
extern Flash flash;

struct WiFiNetwork {
  bool isOn = false;
  std::string name, password;
  int stations = 0; // connected phones
};
extern WiFiNetwork wifi;
extern bool isBluetoothMemoryReleased;

struct Response {
  int code = 0; // 0: no answer
  std::string type, body;
  std::map<std::string, std::string> headers;
};
struct Request {
  std::string method, path; // the path can have parameters
  std::string body;         // the content of the file, for an upload
  std::map<std::string, std::string> headers;
  bool hasFile = false;
  bool isInterrupted = false; // the connection drops halfway through the file
};
// The firmware answers at its next WebServer::handleClient(), for which the caller has to let it run
void request(const Request &request);
extern Response response;

const size_t FIRMWARE_LIMIT = 0x1E0000;
extern std::string installedFirmware;

// The firmware asked for a restart. What follows on the device does not happen: stop the scenario, and call boot()
// again with the same FlashChip
extern bool hasRestarted;

void powerOn(const std::string &flashFile); // starts the clock; flash is read from the file and written back to it

} // namespace sim
