// Bluetooth Classic serial link of the Arduino core 2.x, connected to sim::dongle.
#pragma once

#include "Arduino.h"
#include <functional>
#include <map>

enum esp_spp_role_t { ESP_SPP_ROLE_MASTER = 0, ESP_SPP_ROLE_SLAVE = 1 };
typedef uint16_t esp_spp_sec_t;
#define ESP_SPP_SEC_AUTHENTICATE 0x0012
#define ESP_SPP_SEC_ENCRYPT 0x0024

class BTAddress {
public:
  BTAddress() {}
  BTAddress(String address) : address(address) {}
  operator bool() const { return address.length() > 0; }
  String toString(bool capital = false) const { (void)capital; return address; }

private:
  String address;
};

class BTAdvertisedDevice {
public:
  BTAdvertisedDevice(std::string name, std::string address) : name(name), address(address) {}
  BTAddress getAddress() { return BTAddress(String(address.c_str())); }
  std::string getName() const { return name; }
  int8_t getRSSI() const { return -60; }
  std::string toString() { return name + " " + address; }

private:
  std::string name;
  std::string address;
};

class BTScanResults {
public:
  int getCount();
  BTAdvertisedDevice *getDevice(int i);
};

typedef std::function<void(BTAdvertisedDevice *)> BTAdvertisedDeviceCb;

class BluetoothSerial : public Stream {
public:
  bool begin(String localName = String(), bool isMaster = false);
  int available() override;
  int read() override;
  size_t write(uint8_t c) override;
  using Print::write;
  bool connect(const BTAddress &address, int channel = 0,
               esp_spp_sec_t security = ESP_SPP_SEC_ENCRYPT | ESP_SPP_SEC_AUTHENTICATE,
               esp_spp_role_t role = ESP_SPP_ROLE_MASTER);
  bool connected(int timeout = 0);
  bool disconnect();
  bool discoverAsync(BTAdvertisedDeviceCb callback, int timeout = 0x30 * 1280);
  void discoverAsyncStop() {}
  BTScanResults *getScanResults();
  std::map<int, std::string> getChannels(const BTAddress &address);
};
