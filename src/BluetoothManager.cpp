#include "BluetoothManager.h"
#include "config.h"

#define BT_DISCOVER_TIME  10000
esp_spp_sec_t bt_sec_mask=ESP_SPP_SEC_ENCRYPT|ESP_SPP_SEC_AUTHENTICATE; // or ESP_SPP_SEC_ENCRYPT|ESP_SPP_SEC_AUTHENTICATE to request pincode confirmation
esp_spp_role_t bt_role=ESP_SPP_ROLE_MASTER; // or ESP_SPP_ROLE_MASTER

static const char* const PREF_NAMESPACE = "Bluetooth";
static const char* const PREF_MAC_ADDRESS = "MACAddress";

void BluetoothManager::forgetDevice() {

    Preferences preferences;
    preferences.begin(PREF_NAMESPACE, false);
    preferences.remove(PREF_MAC_ADDRESS);
    preferences.end();
}

void BluetoothManager::init(const char* deviceName) {

    this->deviceName = deviceName;

    serialBT.begin("obd2-car-monitor", true);

    // Init NVS memory for preferences
    this->preferences.begin(PREF_NAMESPACE, false);
}

BluetoothSerial* BluetoothManager::getBtSerial() {
    return &serialBT;
}

bool BluetoothManager::isConnected() {
  return serialBT.connected(1000);
}


void BluetoothManager::checkOrConnect() {

  if (isConnected()) {
    return;
  }

  connectBySavedMAC();

  if (!isConnected()) {

    discoverDevice();
    connectBySavedMAC();
  }
}

void BluetoothManager::discoverDevice() {

  DBG_PRINTLN("BT - Starting discoverAsync...");

  BTScanResults* btDeviceList = serialBT.getScanResults();  // maybe accessing from different threads!
  if (serialBT.discoverAsync([](BTAdvertisedDevice* pDevice) {
      // BTAdvertisedDeviceSet*set = reinterpret_cast<BTAdvertisedDeviceSet*>(pDevice);
      // btDeviceList[pDevice->getAddress()] = * set;
      DBG_PRINTF("BT - >>>>>>>>>>>Found a new device asynchronously: %s\n", pDevice->toString().c_str());
    } )
    ) {
    delay(BT_DISCOVER_TIME);

    DBG_PRINT("BT - Stopping discoverAsync... ");
    serialBT.discoverAsyncStop();
    DBG_PRINTLN("BT - discoverAsync stopped");
    delay(5000);

    if(btDeviceList != NULL && btDeviceList->getCount() > 0) {

      BTAddress addr;
      int channel=0;

      DBG_PRINTLN("BT - Found devices:");
      for (int i=0; i < btDeviceList->getCount(); i++) {

        BTAdvertisedDevice *device=btDeviceList->getDevice(i);

        String deviceName(device->getName().c_str());
        if (!deviceName.equals(this->deviceName)) {
          DBG_PRINTF("BT ----- %s  %s %d [SKIPPING]\n", device->getAddress().toString().c_str(), device->getName().c_str(), device->getRSSI());
          continue;
        }

        DBG_PRINTF("BT ----- %s  %s %d [FOUND]\n", device->getAddress().toString().c_str(), device->getName().c_str(), device->getRSSI());
        std::map<int,std::string> channels=serialBT.getChannels(device->getAddress());
        DBG_PRINTF("BT - scanned for services, found %d\n", channels.size());
        for(auto const &entry : channels) {
          DBG_PRINTF("BT -      channel %d (%s)\n", entry.first, entry.second.c_str());
        }

        addr = device->getAddress();
        if(channels.size() > 0) {
          channel=channels.begin()->first;
        }
      }

      if(addr) {
        DBG_PRINTF("BT - connecting to %s - %d\n", addr.toString().c_str(), channel);

        if (serialBT.connect(addr, channel, bt_sec_mask, bt_role)) {
          DBG_PRINTLN("BT - Connected!; Saving MAC address" + addr.toString());
          this->preferences.putString(PREF_MAC_ADDRESS, addr.toString());
          serialBT.disconnect();
        }
      }

    } else {
      DBG_PRINTLN("BT - Didn't find any devices");
    }
  } else {
    DBG_PRINTLN("BT - Error on discoverAsync f.e. not workin after a \"connect\"");
  }
}

void BluetoothManager::connectBySavedMAC() {

  // MAC address saved in the NVS memory
  pairedDeviceAddress = this->preferences.getString(PREF_MAC_ADDRESS, "");

  if (pairedDeviceAddress != "") {
    DBG_PRINTLN("BT - Saved MAC address: " + pairedDeviceAddress);
    DBG_PRINTLN("BT - Connetting by MAC...");

    BTAddress addr = BTAddress(pairedDeviceAddress);

    if (serialBT.connect(addr)) {
        DBG_PRINTLN("BT - Connected by MAC!");
    }
    else {
      DBG_PRINTLN("BT - Couldn't connect to BT OBD scanner by MAC - Phase 1");
    }
  }
}