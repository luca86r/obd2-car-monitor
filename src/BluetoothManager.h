#pragma once

#include "BluetoothSerial.h"
#include "Arduino.h"
#include "Preferences.h"

class BluetoothManager {
	public:
		void init(const char* deviceName); // the name of the adapter to look for
		static void forgetDevice(); // the next connection starts with a new search
		BluetoothSerial* getBtSerial();
		bool isConnected();
		void checkOrConnect();
		void discoverDevice();
		void connectBySavedMAC();
	
	private:
	
		const char* deviceName = "";
		Preferences preferences;
		String pairedDeviceAddress = "";
		BluetoothSerial serialBT;
};
