#include "WebSetup.h"

#include <ArduinoJson.h>
#include <Update.h>
#include <WiFi.h>
#include <esp_bt.h>

#include "BluetoothManager.h"
#include "ConfigPage.h" // written by web/embed.py during the build

static const char* const NETWORK = "OBD2-SETUP";
static const IPAddress ADDRESS(192, 168, 4, 1);
static const char* const ADDRESS_TEXT = "192.168.4.1";
static const int MAX_STATIONS = 2;
static const char* const NO_FILE = "No file received";

WebSetup::WebSetup(Screens& screens, ELM327Manager& elm327Manager, uint8_t buttonPin) :
    screens(screens),
    elm327Manager(elm327Manager),
    buttonPin(buttonPin),
    server(80),
    updateError(NO_FILE)
{}

void WebSetup::begin(const Settings& currentSettings) {
  settings = currentSettings;

  // Bluetooth is not used until the restart: give its memory back
  esp_bt_controller_mem_release(ESP_BT_MODE_BTDM);

  WiFi.persistent(false);
  WiFi.mode(WIFI_AP);
  // A new one each time. After the start of the radio, which makes the random numbers really random
  snprintf(password, sizeof(password), "%08u", (unsigned)(esp_random() % 100000000));
  WiFi.softAPConfig(ADDRESS, ADDRESS, IPAddress(255, 255, 255, 0));
  WiFi.softAP(NETWORK, password, 1, 0, MAX_STATIONS);

  // Every name leads here, so that phones offer to open the page
  dnsServer.start(53, "*", ADDRESS);

  static const char* headers[] = {"X-Setup"};
  server.collectHeaders(headers, 1);
  server.on("/", HTTP_GET, [this]() {
    server.sendHeader("Content-Encoding", "gzip");
    server.sendHeader("Cache-Control", "no-store");
    server.send_P(200, "text/html; charset=utf-8", (const char*)CONFIG_PAGE, sizeof(CONFIG_PAGE));
  });
  server.on("/api/settings", HTTP_GET, [this]() { sendSettings(); });
  server.on("/api/settings", HTTP_POST, [this]() { receiveSettings(); });
  server.on("/api/update", HTTP_POST, [this]() { endUpdate(); }, [this]() { receiveUpdate(); });
  server.onNotFound([this]() {
    server.sendHeader("Location", String("http://") + ADDRESS_TEXT + "/");
    server.send(302, "text/plain", "");
  });
  server.begin();

  lastStationMs = millis();
}

void WebSetup::loop() {
  dnsServer.processNextRequest();
  server.handleClient();

  int stations = WiFi.softAPgetStationNum();
  if (stations > 0) {
    lastStationMs = millis();
  }
  if (stations != shownStations && restartAtMs == 0) {
    shownStations = stations;
    if (stations > 0) {
      screens.setupConnected(ADDRESS_TEXT);
    }
    else {
      screens.setupNetwork(NETWORK, password);
    }
  }

  bool isRestartDue = restartAtMs != 0 && (long)(millis() - restartAtMs) >= 0;
  bool isAbandoned = millis() - lastStationMs >= SETUP_IDLE_LIMIT_MS;
  if (isRestartDue || isAbandoned || isButtonClicked()) {
    ESP.restart();
  }

  delay(2);
}

bool WebSetup::isButtonClicked() {
  bool isPressed = digitalRead(buttonPin) == LOW;
  if (isPressed != wasButtonPressed) {
    wasButtonPressed = isPressed;
    buttonChangedMs = millis();
  }
  if (millis() - buttonChangedMs < 50) { // the contacts bounce
    return false;
  }
  hasButtonBeenReleased |= !isPressed;
  return isPressed && hasButtonBeenReleased;
}

// Other sites open in the same browser cannot send this header without a permission that is never given
bool WebSetup::isFromPage() {
  return server.header("X-Setup") == "1";
}

// Leaves the time for the answer to arrive
void WebSetup::restartSoon() {
  restartAtMs = millis() + 1000;
}

void WebSetup::sendError(int code, const char* message) {
  server.send(code, "text/plain", message);
}

void WebSetup::sendSettings() {
  JsonDocument json;
  std::string current = settingsToJson(settings);
  std::string defaults = settingsToJson(defaultSettings());
  json["settings"] = serialized(current);
  json["defaults"] = serialized(defaults);
  json["maxScreens"] = (int)Settings::MAX_SCREENS;
  json["maxFirmwareSize"] = ESP.getFreeSketchSpace();
  for (int i = 0; i < MANAGED_PIDS_COUNT; i++) {
    managed_pids pid = (managed_pids)i;
    JsonObject item = json["pids"][keyOf(pid)].to<JsonObject>();
    item["name"] = elm327Manager.getNameForPID(pid);
    item["unit"] = elm327Manager.getUnitForPID(pid);
    item["decimals"] = elm327Manager.getDecimalPointForPID(pid);
    item["min"] = elm327Manager.getMinForPID(pid);
    item["max"] = elm327Manager.getMaxForPID(pid);
  }

  std::string text;
  serializeJson(json, text);
  server.sendHeader("Cache-Control", "no-store");
  server.send_P(200, "application/json", text.data(), text.size());
}

void WebSetup::receiveSettings() {
  if (!isFromPage()) {
    sendError(403, "Not allowed");
    return;
  }

  String body = server.arg("plain");
  Settings received;
  if (!settingsFromJson(body.c_str(), body.length(), received)) {
    sendError(400, "These settings are not valid");
    return;
  }
  if (!saveSettings(received)) {
    sendError(500, "The settings could not be saved");
    return;
  }

  // With another name the saved address would lead back to the old adapter
  if (server.hasArg("forget") || strcmp(received.adapterName, settings.adapterName) != 0) {
    BluetoothManager::forgetDevice();
  }
  settings = received;
  server.send(200, "text/plain", "OK");
  restartSoon();
}

// The bootloader starts with the same byte as the firmware, but it does not have this mark
static bool isFirmware(const uint8_t* start, size_t size) {
  static const uint8_t MARK[] = {0x32, 0x54, 0xCD, 0xAB};
  return size >= 36 && start[0] == 0xE9 && memcmp(start + 32, MARK, sizeof(MARK)) == 0;
}

// Called for each piece of the file
void WebSetup::receiveUpdate() {
  HTTPUpload& upload = server.upload();

  if (upload.status == UPLOAD_FILE_START) {
    if (!isFromPage()) {
      updateError = "Not allowed";
    }
    else if (!Update.begin(UPDATE_SIZE_UNKNOWN)) {
      updateError = "The update could not start";
    }
    else {
      updateError = NULL;
      screens.updating();
      shownStations = -1; // draw the normal screen again if the update fails
    }
  }
  else if (updateError != NULL) {
    return;
  }
  else if (upload.status == UPLOAD_FILE_WRITE) {
    if (upload.totalSize == 0 && !isFirmware(upload.buf, upload.currentSize)) {
      updateError = "This file is not a firmware for this device";
      Update.abort();
    }
    else if (Update.write(upload.buf, upload.currentSize) != upload.currentSize) {
      updateError = "This file is not a valid firmware, or it is too large";
      Update.abort();
    }
  }
  else if (upload.status == UPLOAD_FILE_END) {
    if (!Update.end(true)) {
      updateError = "This file is not a valid firmware";
    }
  }
  else {
    updateError = "The upload was interrupted";
    Update.abort();
  }
}

void WebSetup::endUpdate() {
  if (!isFromPage()) {
    sendError(403, "Not allowed");
  }
  else if (updateError != NULL) {
    sendError(400, updateError);
  }
  else {
    server.send(200, "text/plain", "OK");
    restartSoon();
  }
  updateError = NO_FILE;
}
