// Minimal Arduino API for running the firmware on a desktop. Time is virtual: see DeviceSim.h.
#pragma once

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

using std::abs;
using std::isinf;
using std::isnan;
using std::max;
using std::min;
using std::round;

typedef uint8_t byte;
typedef bool boolean;

#define HIGH 1
#define LOW 0
#define INPUT 0x01
#define OUTPUT 0x03
#define INPUT_PULLUP 0x05
#define DEC 10
#define HEX 16
#define PROGMEM
#define pgm_read_byte(address) (*(const uint8_t *)(address))
#define PI 3.1415926535897932384626433832795
#define constrain(amt, low, high) ((amt) < (low) ? (low) : ((amt) > (high) ? (high) : (amt)))
#define radians(degrees) ((degrees) * PI / 180)

class __FlashStringHelper;
#define F(s) (reinterpret_cast<const __FlashStringHelper *>(s))

unsigned long millis();
unsigned long micros();
void delay(uint32_t ms);
void delayMicroseconds(uint32_t us);
void yield();
void pinMode(uint8_t pin, uint8_t mode);
void digitalWrite(uint8_t pin, uint8_t value);
int digitalRead(uint8_t pin);

class String {
public:
  String() {}
  String(const char *s) : text(s ? s : "") {}
  String(const __FlashStringHelper *s) : String(reinterpret_cast<const char *>(s)) {}
  explicit String(char c) : text(1, c) {}
  explicit String(int v) : text(std::to_string(v)) {}
  explicit String(unsigned v) : text(std::to_string(v)) {}
  explicit String(long v) : text(std::to_string(v)) {}
  explicit String(unsigned long v) : text(std::to_string(v)) {}
  explicit String(float v, unsigned decimals = 2) : String((double)v, decimals) {}
  explicit String(double v, unsigned decimals = 2) {
    char buffer[64];
    snprintf(buffer, sizeof(buffer), "%.*f", (int)decimals, v);
    text = buffer;
  }

  const char *c_str() const { return text.c_str(); }
  unsigned length() const { return text.size(); }
  bool equals(const String &other) const { return text == other.text; }
  bool operator==(const String &other) const { return text == other.text; }
  bool operator!=(const String &other) const { return text != other.text; }
  String &operator+=(const String &other) { text += other.text; return *this; }

private:
  std::string text;
};

inline String operator+(String a, const String &b) { return a += b; }
inline String operator+(String a, const char *b) { return a += String(b); }
inline String operator+(const char *a, const String &b) { return String(a) += b; }
inline String operator+(String a, float b) { return a += String(b); }
inline String operator+(String a, int b) { return a += String(b); }

class Print {
public:
  virtual ~Print() = default;
  virtual size_t write(uint8_t c) = 0;
  virtual size_t write(const uint8_t *data, size_t size) {
    for (size_t i = 0; i < size; i++) write(data[i]);
    return size;
  }
  size_t print(const char *s) { return write((const uint8_t *)s, strlen(s)); }
  size_t print(const String &s) { return print(s.c_str()); }
  size_t print(const __FlashStringHelper *s) { return print(reinterpret_cast<const char *>(s)); }
  size_t print(char c) { return write((uint8_t)c); }
  size_t print(int v) { return print(String(v)); }
  size_t print(unsigned v) { return print(String(v)); }
  size_t print(long v) { return print(String(v)); }
  size_t print(unsigned long v) { return print(String(v)); }
  size_t print(double v, int decimals = 2) { return print(String(v, decimals)); }
  size_t println() { return print("\r\n"); }
  template <class T> size_t println(const T &v) { return print(v) + println(); }
  template <class... Args> size_t printf(const char *format, Args... args) {
    char buffer[256];
    snprintf(buffer, sizeof(buffer), format, args...);
    return print(buffer);
  }
};

class Stream : public Print {
public:
  virtual int available() = 0;
  virtual int read() = 0;
};

class HardwareSerial : public Stream {
public:
  void begin(unsigned long) {}
  int available() override { return 0; }
  int read() override { return -1; }
  size_t write(uint8_t) override { return 1; }
  using Print::write;
};
extern HardwareSerial Serial;

struct EspClass {
  const char *getChipModel() { return "ESP32-SIM"; }
  uint8_t getChipRevision() { return 3; }
  uint8_t getChipCores() { return 2; }
  uint32_t getCpuFreqMHz() { return 240; }
  uint32_t getFlashChipSize() { return 4 * 1024 * 1024; }
  uint32_t getPsramSize() { return 0; }
  uint32_t getFreeHeap() { return 280 * 1024; }
  uint32_t getFreeSketchSpace() { return 0x1E0000; }
  void restart(); // see sim::hasRestarted
};
inline EspClass ESP;

uint32_t esp_random();

// FreeRTOS, as exposed by the ESP32 core
typedef void *TaskHandle_t;
typedef void (*TaskFunction_t)(void *);
typedef int BaseType_t;
typedef unsigned UBaseType_t;
typedef uint32_t TickType_t;
#define pdPASS 1
#define portTICK_PERIOD_MS 1
#define pdMS_TO_TICKS(ms) (ms)
BaseType_t xTaskCreatePinnedToCore(TaskFunction_t code, const char *name, uint32_t stackSize, void *parameter,
                                   UBaseType_t priority, TaskHandle_t *handle, BaseType_t core);
void vTaskDelete(TaskHandle_t task);
void vTaskDelay(TickType_t ticks);
