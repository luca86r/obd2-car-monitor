#include "DeviceSim.h"

#include "Arduino.h"
#include "BluetoothSerial.h"
#include "Preferences.h"
#include "SPI.h"
#include "Update.h"
#include "WebServer.h"
#include "WiFi.h"
#include "esp_bt.h"
#include "Wire.h"

#include <condition_variable>
#include <deque>
#include <fstream>
#include <mutex>
#include <thread>

HardwareSerial Serial;
TwoWire Wire;
SPIClass SPI;

namespace sim {

Car car;
Dongle dongle;
Panel panel;
Flash flash;
std::vector<std::pair<std::string, std::string>> otherBluetoothDevices;
int discoveries = 0;
WiFiNetwork wifi;
bool isBluetoothMemoryReleased = false;
Response response;
std::string installedFirmware;
bool hasRestarted = false;

// ---------------------------------------------------------------- scheduler

const uint64_t SLICE_US = 1000;
const uint64_t BRANCH_US = 5; // time charged for each branch of firmware code
const uint64_t POLL_US = 20;  // time charged for each look at the serial port

struct Task {
  std::condition_variable turn;
  uint64_t wakeUs = 0;
};

static std::mutex baton;
static Task *const mainTask = new Task;
static std::vector<Task *> tasks = {mainTask};
static Task *current = mainTask;
static uint64_t nowUs = 0;
static uint64_t sliceEndUs = SLICE_US;
static int noSwitch = 0; // > 0 while simulator code runs
static bool poweredOn = false; // global constructors run before the scheduler exists

struct Atomic {
  Atomic() { noSwitch++; }
  ~Atomic() { noSwitch--; }
};

static void reschedule(bool selfDeleted = false) {
  Task *self = current;
  Task *next = nullptr;
  {
    Atomic atomic;
    size_t start = 0;
    for (size_t i = 0; i < tasks.size(); i++)
      if (tasks[i] == self) start = i + 1;
    while (!next) {
      uint64_t earliest = UINT64_MAX;
      for (size_t i = 0; i < tasks.size() && !next; i++) {
        Task *task = tasks[(start + i) % tasks.size()];
        if (task->wakeUs <= nowUs) next = task;
        earliest = std::min(earliest, task->wakeUs);
      }
      if (!next) nowUs = earliest;
    }
    sliceEndUs = nowUs + SLICE_US;
  }
  if (next == self && !selfDeleted) return;

  std::unique_lock<std::mutex> lock(baton);
  current = next;
  next->turn.notify_one();
  // A deleted task waits here for ever: like on the device, its stack is never unwound
  self->turn.wait(lock, [self] { return current == self; });
}

static int stopped = 0;
ClockStopped::ClockStopped() { stopped++; }
ClockStopped::~ClockStopped() { stopped--; }

static void spend(uint64_t us) {
  if (!poweredOn || stopped > 0) return;
  nowUs += us;
  if (noSwitch == 0 && nowUs >= sliceEndUs) reschedule();
}

static void sleepUs(uint64_t us) {
  current->wakeUs = nowUs + us;
  reschedule();
}

double nowMs() { return nowUs / 1000.0; }
int liveTasks() { return tasks.size() - 1; }

} // namespace sim

using namespace sim;

extern "C" void __sanitizer_cov_trace_pc() { spend(BRANCH_US); }

unsigned long millis() { spend(1); return (uint32_t)(nowUs / 1000); }
unsigned long micros() { spend(1); return (uint32_t)nowUs; }
void delay(uint32_t ms) { sleepUs((uint64_t)ms * 1000); }
void delayMicroseconds(uint32_t us) { sleepUs(us); }
void yield() { reschedule(); }
void vTaskDelay(TickType_t ticks) { delay(ticks); }

BaseType_t xTaskCreatePinnedToCore(TaskFunction_t code, const char *, uint32_t, void *parameter, UBaseType_t,
                                   TaskHandle_t *handle, BaseType_t) {
  Atomic atomic;
  Task *task = new Task;
  std::thread([task, code, parameter] {
    {
      std::unique_lock<std::mutex> lock(baton);
      task->turn.wait(lock, [task] { return current == task; });
    }
    code(parameter);
    fprintf(stderr, "a FreeRTOS task returned: the device would crash\n");
    abort();
  }).detach();
  tasks.push_back(task);
  if (handle) *handle = task;
  return pdPASS;
}

void vTaskDelete(TaskHandle_t handle) {
  Task *task = handle ? (Task *)handle : current;
  {
    Atomic atomic;
    tasks.erase(std::remove(tasks.begin(), tasks.end(), task), tasks.end());
  }
  if (task == current) reschedule(true);
}

// ---------------------------------------------------------------- button

static std::map<uint8_t, int> pins;

void sim::setPin(uint8_t pin, int value) { Atomic atomic; pins[pin] = value; }
void pinMode(uint8_t pin, uint8_t mode) { Atomic atomic; if (!pins.count(pin)) pins[pin] = mode == INPUT_PULLUP ? HIGH : LOW; }
void digitalWrite(uint8_t pin, uint8_t value) { setPin(pin, value); }
int digitalRead(uint8_t pin) { Atomic atomic; return pins.count(pin) ? pins[pin] : LOW; }

// ---------------------------------------------------------------- panel

uint8_t TwoWire::endTransmission(bool) {
  static size_t position = 0;
  static Task *drawing = nullptr; // task halfway through a frame
  size_t size = buffer.size();
  {
    Atomic atomic;
    if (size >= 2 && buffer[0] == 0x00 && buffer[1] == 0x22) { // page address: a new frame begins
      if (drawing && drawing != current && std::count(tasks.begin(), tasks.end(), drawing)) panel.conflicts++;
      drawing = current;
      position = 0;
    } else if (size >= 1 && buffer[0] == 0x40) { // pixels
      if (drawing != current) panel.conflicts++;
      for (size_t i = 1; i < size; i++) panel.memory[position++ % sizeof(panel.memory)] = buffer[i];
      if (position >= sizeof(panel.memory)) {
        panel.frames++;
        drawing = nullptr;
        position = 0;
      }
    }
    buffer.clear();
  }
  sleepUs((size + 1) * 9 * 1000 / 400); // 400 kHz, 9 clocks per byte
  return 0;
}

// ---------------------------------------------------------------- flash

static std::string flashFile;

void sim::powerOn(const std::string &file) {
  poweredOn = true;
  flashFile = file;
  std::ifstream in(file);
  std::string key, value;
  while (std::getline(in, key) && std::getline(in, value)) flash.values[key] = value;
}

static void saveFlash() {
  if (flashFile.empty()) return;
  std::ofstream out(flashFile);
  for (auto &entry : flash.values) out << entry.first << "\n" << entry.second << "\n";
}

bool Preferences::begin(const char *name, bool, const char *) { Atomic atomic; ns = name; return true; }

size_t Preferences::put(const char *key, const std::string &value, size_t size) {
  Atomic atomic;
  if (ns.empty() || strlen(key) > 15) return 0; // NVS limit on key length
  std::string path = ns + "/" + key;
  if (!flash.values.count(path) || flash.values[path] != value) {
    flash.values[path] = value;
    flash.writes[path]++;
    saveFlash();
  }
  return size;
}

static bool lookup(const std::string &ns, const char *key, std::string &value) {
  auto found = flash.values.find(ns + "/" + key);
  if (ns.empty() || found == flash.values.end()) return false;
  value = found->second;
  return true;
}

size_t Preferences::putInt(const char *key, int32_t value) { return put(key, std::to_string(value), 4); }
size_t Preferences::putBool(const char *key, bool value) { return put(key, value ? "1" : "0", 1); }
size_t Preferences::putString(const char *key, const char *value) { return put(key, value, strlen(value)); }
int32_t Preferences::getInt(const char *key, int32_t defaultValue) {
  Atomic atomic;
  std::string value;
  return lookup(ns, key, value) ? atoi(value.c_str()) : defaultValue;
}
bool Preferences::getBool(const char *key, bool defaultValue) { return getInt(key, defaultValue) != 0; }
String Preferences::getString(const char *key, String defaultValue) {
  Atomic atomic;
  std::string value;
  return lookup(ns, key, value) ? String(value.c_str()) : defaultValue;
}

bool Preferences::remove(const char *key) {
  Atomic atomic;
  bool isRemoved = !ns.empty() && flash.values.erase(ns + "/" + key) > 0;
  if (isRemoved) saveFlash();
  return isRemoved;
}

// ---------------------------------------------------------------- restart, Wi-Fi, web server, update

void EspClass::restart() {
  hasRestarted = true;
  if (current != mainTask) vTaskDelete(NULL); // loop() belongs to the test, which looks at hasRestarted
}

uint32_t esp_random() { return 1234567; }

int esp_bt_controller_mem_release(esp_bt_mode_t) {
  isBluetoothMemoryReleased = true;
  return 0;
}

bool WiFiClass::mode(wifi_mode_t mode) { wifi.isOn = mode == WIFI_AP; return true; }
bool WiFiClass::softAP(const char *name, const char *password, int, int, int) {
  wifi.name = name;
  wifi.password = password;
  return true;
}
uint8_t WiFiClass::softAPgetStationNum() { return wifi.stations; }

static Request pendingRequest;
static std::map<std::string, std::string> pendingHeaders;
static bool isRequestPending = false;

void sim::request(const Request &request) {
  Atomic atomic;
  pendingRequest = request;
  isRequestPending = true;
  response = Response();
}

void WebServer::handleClient() {
  if (!isRequestPending) return;
  isRequestPending = false;
  pendingHeaders.clear();
  const Request &request = pendingRequest;
  std::string path = request.path.substr(0, request.path.find('?'));
  for (Route &route : routes) {
    if (route.path != path || (route.method == HTTP_GET ? "GET" : "POST") != request.method) continue;
    if (request.hasFile && route.upload) {
      auto send = [&](HTTPUploadStatus status, size_t total, size_t size) {
        currentUpload.status = status;
        currentUpload.totalSize = total;
        currentUpload.currentSize = size;
        if (size > 0) memcpy(currentUpload.buf, request.body.data() + total, size);
        route.upload();
      };
      send(UPLOAD_FILE_START, 0, 0);
      size_t length = request.isInterrupted ? request.body.size() / 2 : request.body.size(), sent = 0;
      while (sent < length) {
        size_t size = std::min(length - sent, sizeof(currentUpload.buf));
        send(UPLOAD_FILE_WRITE, sent, size);
        sent += size;
      }
      send(request.isInterrupted ? UPLOAD_FILE_ABORTED : UPLOAD_FILE_END, sent, 0);
      if (request.isInterrupted) return; // nobody to answer to
    }
    route.handler();
    return;
  }
  if (notFound) notFound();
}

String WebServer::header(const char *name) {
  bool isCollected = std::count(collected.begin(), collected.end(), name) > 0; // the real one drops the others
  return isCollected ? String(pendingRequest.headers[name].c_str()) : String();
}
bool WebServer::hasArg(const char *name) {
  return pendingRequest.path.find("?" + std::string(name) + "=") != std::string::npos;
}
String WebServer::arg(const char *name) { return std::string(name) == "plain" ? pendingRequest.body.c_str() : ""; }
void WebServer::sendHeader(const String &name, const String &value) { pendingHeaders[name.c_str()] = value.c_str(); }
void WebServer::send_P(int code, const char *type, const char *content, size_t size) {
  response.type = type;
  response.body.assign(content, size);
  response.headers = pendingHeaders;
  response.code = code;
}

bool UpdateClass::begin(size_t) {
  received.clear();
  return isRunning = true;
}
size_t UpdateClass::write(uint8_t *data, size_t size) {
  if (!isRunning || received.size() + size > FIRMWARE_LIMIT) return 0;
  received.append((char *)data, size);
  return size;
}
bool UpdateClass::end(bool) {
  if (!isRunning || received.empty()) return false;
  isRunning = false;
  installedFirmware = received;
  return true;
}
void UpdateClass::abort() { isRunning = false; }

// ---------------------------------------------------------------- car and ELM327

static std::string hex(unsigned value, int digits) {
  char buffer[16];
  snprintf(buffer, sizeof(buffer), "%0*X", digits, value);
  return buffer;
}

static unsigned percent(float value) { return lroundf(value * 255 / 100); }

// ISO 15765-4: "43", number of codes, then two bytes for each code
static std::string dtcResponse() {
  std::string bytes = "43" + hex(car.dtcs.size(), 2);
  for (auto &code : car.dtcs) {
    unsigned system = std::string("PCBU").find(code[0]);
    bytes += hex(system * 4 + (code[1] - '0'), 1) + code.substr(2);
  }
  if (bytes.size() <= 14) return bytes + "\r";

  // Longer than one CAN frame: the ELM327 prints the length and then numbered lines
  std::string text = hex(bytes.size() / 2, 3) + "\r0:" + bytes.substr(0, 12) + "\r";
  for (size_t i = 12, line = 1; i < bytes.size(); i += 14, line++) {
    std::string part = bytes.substr(i, 14);
    part.resize(14, 'A'); // padding
    text += hex(line % 16, 1) + ":" + part + "\r";
  }
  return text;
}

static std::string answerTo(const std::string &command) {
  if (command.rfind("AT", 0) == 0) {
    if (command == "ATRV") return String(car.batteryVoltage, 1).c_str() + std::string("V\r");
    if (command == "ATZ") return "ELM327 v2.2\r";
    return "OK\r";
  }
  if (!car.ecuOn) return "UNABLE TO CONNECT\r";
  if (command == "03") return car.failing.count("03") ? "NO DATA\r" : dtcResponse();

  // The library appends the number of expected responses to the request
  std::string pid = command.substr(0, command[0] == '2' ? 6 : 4);
  if (car.failing.count(pid)) return "NO DATA\r";

  std::string data;
  if (pid == "0100") data = "BE3EA813";
  if (pid == "0104") data = hex(percent(car.engineLoad), 2);
  if (pid == "0105") data = hex(car.coolantTemp + 40, 2);
  if (pid == "010B") data = hex(lroundf(car.manifoldPressure), 2);
  if (pid == "010C") data = hex(car.rpm * 4, 4);
  if (pid == "012C") data = hex(percent(car.commandedEgr), 2);
  if (pid == "012D") data = hex(lroundf((car.egrError + 100) * 128 / 100), 2);
  if (pid == "013C") data = hex(lroundf((car.catalystTemp[0][0] + 40) * 10), 4);
  if (pid == "013D") data = hex(lroundf((car.catalystTemp[1][0] + 40) * 10), 4);
  if (pid == "013E") data = hex(lroundf((car.catalystTemp[0][1] + 40) * 10), 4);
  if (pid == "013F") data = hex(lroundf((car.catalystTemp[1][1] + 40) * 10), 4);
  if (pid == "015C") data = hex(car.oilTemp + 40, 2);
  if (pid == "223274") data = hex(percent(car.dpfRegeneration), 2);
  if (pid == "223275") data = hex(lroundf(car.dpfDirtLevel), 2);
  if (pid == "223277") data = hex(car.dpfKmSinceRegeneration, 6);
  if (data.empty()) return "NO DATA\r";
  return char(pid[0] + 4) + pid.substr(1) + data + "\r";
}

struct Pending {
  uint64_t atUs;
  std::string text;
};
static bool linked = false;
static std::string typed;           // command being received
static bool discardLine = false;    // the rest of a line that aborted a command
static std::deque<Pending> pending; // answers on their way
static std::deque<char> receivedChars;

int Dongle::count(const std::string &prefix, double sinceMs) const {
  Atomic atomic;
  return std::count_if(received.begin(), received.end(),
                       [&](const Command &c) { return c.ms >= sinceMs && c.text.rfind(prefix, 0) == 0; });
}

void Dongle::dropLink() {
  Atomic atomic;
  inRange = false;
  linked = false;
  typed.clear();
  discardLine = false;
  pending.clear();
  receivedChars.clear();
}

static void dongleReceive(char c) {
  if (!linked || !dongle.answers) return;
  if (dongle.abortsOnInput && !discardLine && !pending.empty() && pending.back().atUs > nowUs) {
    pending.clear();
    pending.push_back({nowUs + 5000, "STOPPED\r\r>"});
    discardLine = true;
  }
  if (c != '\r') {
    if (c != ' ') typed += toupper(c);
    return;
  }
  if (!discardLine) {
    dongle.received.push_back({nowMs(), typed});
    uint64_t start = pending.empty() ? nowUs : std::max(nowUs, pending.back().atUs);
    pending.push_back({start + (typed.rfind("AT", 0) == 0 ? 15000 : 50000), answerTo(typed) + "\r>"});
  }
  discardLine = false;
  typed.clear();
}

// ---------------------------------------------------------------- Bluetooth

static std::vector<BTAdvertisedDevice> found;

int BTScanResults::getCount() { return found.size(); }
BTAdvertisedDevice *BTScanResults::getDevice(int i) { return &found[i]; }

bool BluetoothSerial::begin(String, bool) { return true; }

int BluetoothSerial::available() {
  spend(POLL_US);
  Atomic atomic;
  while (!pending.empty() && pending.front().atUs <= nowUs) {
    for (char c : pending.front().text) receivedChars.push_back(c);
    pending.pop_front();
  }
  return receivedChars.size();
}

int BluetoothSerial::read() {
  Atomic atomic;
  if (receivedChars.empty()) return -1;
  char c = receivedChars.front();
  receivedChars.pop_front();
  return c;
}

size_t BluetoothSerial::write(uint8_t c) { Atomic atomic; dongleReceive(c); return 1; }

bool BluetoothSerial::connect(const BTAddress &address, int, esp_spp_sec_t, esp_spp_role_t) {
  disconnect();
  bool reachable = dongle.inRange && address.toString() == String(dongle.mac.c_str());
  delay(reachable ? 800 : 5000);
  linked = reachable && dongle.inRange;
  return linked;
}

bool BluetoothSerial::connected(int timeout) {
  if (!linked && timeout > 0) delay(timeout);
  return linked;
}

bool BluetoothSerial::disconnect() {
  Atomic atomic;
  linked = false;
  pending.clear();
  receivedChars.clear();
  typed.clear();
  return true;
}

bool BluetoothSerial::discoverAsync(BTAdvertisedDeviceCb callback, int) {
  if (linked) return false;
  {
    Atomic atomic;
    discoveries++;
    found.clear();
    for (auto &device : otherBluetoothDevices) found.emplace_back(device.first, device.second);
    if (dongle.inRange) found.emplace_back(dongle.name, dongle.mac);
  }
  for (auto &device : found) callback(&device);
  return true;
}

BTScanResults *BluetoothSerial::getScanResults() { static BTScanResults results; return &results; }
std::map<int, std::string> BluetoothSerial::getChannels(const BTAddress &) { return {{1, "SPP"}}; }
