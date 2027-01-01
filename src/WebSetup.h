#pragma once

#include <DNSServer.h>
#include <WebServer.h>

#include "Screens.h"
#include "Settings.h"

// Setup mode: the device creates a Wi-Fi network and serves the page to change the settings (folder web/).
// It takes the place of the normal firmware from the start of the device until the next restart, because there is not
// enough memory for Wi-Fi and Bluetooth together: with both the device crashes.
class WebSetup {
  public:
    WebSetup(Screens& screens, ELM327Manager& elm327Manager, uint8_t buttonPin);
    void begin(const Settings& settings);
    void loop();

  private:
    Screens& screens;
    ELM327Manager& elm327Manager; // only for the names and the ranges of the PIDs
    uint8_t buttonPin;
    Settings settings;

    WebServer server;
    DNSServer dnsServer;
    char password[9];

    int shownStations = -1;
    unsigned long lastStationMs = 0;
    bool wasButtonPressed = true; // it is still held down when this mode starts
    bool hasButtonBeenReleased = false;
    unsigned long buttonChangedMs = 0;
    unsigned long restartAtMs = 0; // 0: not requested
    const char* updateError; // NULL: the new firmware is ready

    bool isButtonClicked();
    bool isFromPage();
    void restartSoon();
    void sendError(int code, const char* message);
    void sendSettings();
    void receiveSettings();
    void receiveUpdate();
    void endUpdate();
};
