# OBD2 Car Monitor
An **ESP32** project that displays PIDs from a car through the OBD2 interface.

> [!IMPORTANT]
> The code is written for one specific set of hardware, the only one it has been tried on: an ESP32 DevKitC v1, a 128x64 SSD1306 display, a vGate vLinker MC+ dongle and an Opel Astra J (A17DTR). See it as a working example, not as a list of requirements: other boards, dongles and cars are welcome. [Using different hardware](#-73-using-different-hardware) explains what may need to change.

- [OBD2 Car Monitor](#obd2-car-monitor)
  - [📄 1. Features](#-1-features)
  - [🎛️ 2. Working modes](#️-2-working-modes)
    - [🤏 2.1. Manual](#-21-manual)
    - [➰️ 2.2. Loop](#️-22-loop)
    - [🤖 2.3. Automatic](#-23-automatic)
    - [💨 2.4. DPF regeneration](#-24-dpf-regeneration)
  - [⚙️ 3. Setup from the phone](#️-3-setup-from-the-phone)
  - [🔌 4. OBD2 (ELM327) Interface compatibility](#-4-obd2-elm327-interface-compatibility)
  - [🚗 5. Car compatibility](#-5-car-compatibility)
  - [📟️ 6. Supported PIDs](#️-6-supported-pids)
  - [🪛 7. Hardware](#-7-hardware)
    - [📃 7.1. Parts](#-71-parts)
    - [🪡 7.2. Wiring](#-72-wiring)
    - [🧩 7.3. Using different hardware](#-73-using-different-hardware)
  - [🖥️ 8. Demo of the screens](#️-8-demo-of-the-screens)
  - [🧪 9. Tests](#-9-tests)

## 📄 1. Features
Features list:
* Connects to an OBD2 Bluetooth dongle equipped with ELM327/ELM329 chip
* Bluetooth discovery and pairing by device name
* Automatically reconnects if the connection is lost
* Communicates with the ELM327 chip to query car PIDs
* Auto-starts on car ignition (available only if USB power is on/off based on car ignition state)
* Fast (low-lag) reading of PID values; only necessary PIDs are read
* Reads non-standard PIDs, particularly the DPF parameters of diesel car
* Displays the progress of a DPF regeneration while it runs and its result when it ends
* Manual selection of desired PIDs to display (via button)
* Remembers last selected PID or mode
* Loop mode: displays the screens in sequence
* Automatic mode: displays specific PIDs based on conditions
* Screens with one to four values, as a number, an arc or a chart of the last minute
* Setup from the phone, through a web page on the device: screens, modes, name of the OBD2 dongle, firmware update

## 🎛️ 2. Working modes
Supported modes:
* [Manual](#-manual)
* [Loop](#️-loop)
* [Automatic](#-automatic)
* [DPF regeneration](#-dpf-regeneration)

### 🤏 2.1. Manual
Manually select the desired screen.
A single press of the main button shows the next one, a double press the previous one.

### ➰️ 2.2. Loop
Cycles through the screens in sequence.

To activate this mode:
1. Use the main button to scroll through the screens with a single press
2. After the last one ("RPM" on a new device) comes the screen of the trouble codes, where each press shows the next code
3. After the last code, press the main button once more to enable loop mode
4. The mode is active when the letter "L" appears.
 
To deactivate the loop mode press the main button once.

### 🤖 2.3. Automatic
Display some specific PID based on some specific conditions, in this order:
* for 10 seconds after the engine stops: the EGR error
* when the engine is off, and for the first 30 seconds: the battery voltage
* when the DPF level is 80% or more: the DPF level
* when the engine is running and the coolant is below 65C°: the coolant temperature
* otherwise the last manually selected screen.

Each rule can be changed or switched off from the [setup page](#️-3-setup-from-the-phone).

To activate this mode, long press the main button until the letter "A" appears, then release it.
To deactivate long press the main button again.

### 💨 2.4. DPF regeneration
This mode is automatically activated when the DPF regeneration process start.
When the process end, the last PID or mode is automatically restored.
During the regeneration process the following informations are always displayed, together:
* DPF regeneration progress in percentage (PID "DPF_REGEN_STATUS")
* filter level (PID "DPF_DIRT_LEVEL") and time elapsed.

When it ends, the filter level before and after is displayed for 15 seconds, with one of these titles:
* "CLEANING DONE": the kilometers since the last regeneration (PID "DPF_KMS_SINCE") started again from zero
* "STOPPED AT ...%": they did not, or the engine was switched off
* "CLEANING OVER": it is not possible to tell.


## ⚙️ 3. Setup from the phone
1. Hold the main button for 5 seconds, even while the device is searching for the dongle. It restarts and creates the Wi-Fi network "OBD2-SETUP".
2. Scan the QR code on the display with the camera of the phone, or type the password shown. It changes every time.
3. The phone offers to open the page. If it does not, open `http://192.168.4.1` in the browser. No internet connection is needed; if the phone asks, stay connected to this network.
4. Choose the screens, the modes and the name of the OBD2 dongle, then press "Save and restart".

The car is not read during the setup, because Bluetooth is off. To go back without saving press the button; it also ends by itself after 5 minutes with no phone connected.

To update the firmware from the page, choose the file `.pio/build/esp32dev/firmware.bin` made by `pio run`. The settings are kept. Some phones do not allow choosing a file in the window that opens by itself: use the browser.

**Updating from a version without the setup page:** the first time upload it with the cable (`pio run -t upload`), because the memory is divided differently. The saved dongle is kept.

## 🔌 4. OBD2 (ELM327) Interface compatibility
Requires an OBD2 Bluetooth adapter with an ELM327 (or ELM329) chip.  
Due to compatibility with the [ELMduino project](https://github.com/PowerBroker2/ELMduino), only Bluetooth Classic is supported; BLE (Bluetooth Low Energy) currently doesn't work.

Tested with:
* vGate vLinker MC+ (Bluetooth) through Bluetooth Classic (not BLE): [https://www.vgatemall.com/products-detail/i-5/](https://www.vgatemall.com/products-detail/i-5/)

## 🚗 5. Car compatibility
Currently tested with the following cars/engines:
* Opel/Vauxhall Astra J (Engine code A17DTR)

On other cars expect the standard PIDs to work if the engine control unit supports them, but not the DPF ones: see [Using different hardware](#-73-using-different-hardware).

## 📟️ 6. Supported PIDs
See also the file [ELM327Manager.h](https://github.com/luca86r/obd2-car-monitor/blob/master/src/ELM327Manager.h)


|      **id**      |  **Name**  |            **Description**             |  **Unit**  | **Decimal** | **Minimun value** | **Maximun value** | **Read delay in ms** |
|------------------|------------|----------------------------------------|------------|-------------|-------------------|-------------------|----------------------|
| BATTERY_VOLTAGE  | Battery    | Battery voltage                        | Voltage    |           2 |                12 |              15.5 |                 1000 |
| COMMANDEDEGR     | Cmd EGR    | Commanded EGR                          | Percentage |           2 |                 0 |               100 |                    0 |
| EGRERROR         | EGR Error  | EGR Error                              | Percentage |           2 |              -101 |               101 |                    0 |
| MANIFOLDPRESSURE | Manifold   | Manifold pressure                      | Bar        |           2 |                 0 |               1.6 |                    0 |
| DPF_DIRT_LEVEL   | DPF level  | DPF level                              | Percentage |           0 |                 0 |               100 |                10000 |
| DPF_KMS_SINCE    | DPF last   | Km since last DPF regeneration         | Kilometer  |           0 |                 0 |               500 |                10000 |
| DPF_REGEN_STATUS | DPF Regen. | DPF regeneration progress              | Percentage |           0 |                 0 |               100 |                 5000 |
| ENG_COOLANT_TEMP | ECT        | Engine Coolant Temperature             | Celsius    |           0 |               -20 |               120 |                 1000 |
| OIL_TEMP         | Oil        | Engine oil temperature                 | Celsius    |           0 |               -20 |               120 |                 1000 |
| CAT_TEMP_B1S1    | B1 S1      | Catalyst temperature, Bank 1, Sensor 1 | Celsius    |           0 |               -20 |               800 |                 1000 |
| CAT_TEMP_B1S2    | B1 S2      | Catalyst temperature, Bank 1, Sensor 2 | Celsius    |           0 |               -20 |               800 |                 1000 |
| CAT_TEMP_B2S1    | B2 S1      | Catalyst temperature, Bank 2, Sensor 1 | Celsius    |           0 |               -20 |               800 |                 1000 |
| CAT_TEMP_B2S2    | B2 S2      | Catalyst temperature, Bank 2, Sensor 2 | Celsius    |           0 |               -20 |               800 |                 1000 |
| ENG_LOAD         | Load       | Engine load                            | Percentage |           0 |                 0 |               100 |                  500 |
| ENG_RPM          | RPM        | Engine RPM                             | -          |           0 |                 0 |              6000 |                  500 |

	
## 🪛 7. Hardware
### 📃 7.1. Parts
* n°1 ESP32 (ESP-WROOM-32) DevKitC v1
* n°1 Display SSD1306 128px * 64px
* n°1 Mini push button
* 3D printed case (ex. https://www.thingiverse.com/thing:5171826)

### 🪡 7.2. Wiring
[Fritzing](https://fritzing.org/) project: [sketch-fritzing.fzz](https://github.com/luca86r/obd2-car-monitor/blob/master/sketch-fritzing.fzz)

![Fritzing](https://github.com/luca86r/obd2-car-monitor/blob/master/sketch-fritzing.jpg?raw=true)

### 🧩 7.3. Using different hardware
This is what the code takes for granted today, and where to look if your hardware is different. Nothing outside the "Tried with" column has been tested yet.

| | **Tried with** | **What the code expects** | **Where to change it** |
|---|---|---|---|
| Board | ESP32 DevKitC v1 (ESP32-D0WDQ6, 4 MB of flash, no PSRAM) | An original ESP32 with at least 4 MB of flash. The ESP32-S2, S3, C3 and C6 cannot work: they have no Bluetooth Classic | `platformio.ini` |
| Display | SSD1306, 128x64, I2C | I2C address `0x3C`, SDA on GPIO 21 and SCL on GPIO 22. The screens are drawn for 128x64 pixels in one color. Displays with another controller, such as the SH1106, need another library | `src/main.cpp`, `src/Screens.cpp` |
| Button | Push button between GPIO 13 and GND | The internal pull-up is used, no resistor needed | `BUTTON_MAIN` in `src/main.cpp` |
| OBD2 dongle | vGate vLinker MC+ | ELM327 commands over Bluetooth Classic. It is searched by name, "vLinker MC-Android" on a new device | [Setup page](#️-3-setup-from-the-phone), no need to change the code |
| Car | Opel Astra J, A17DTR diesel engine | CAN bus, with the engine control unit at the address `7E0` | `src/ELM327Manager.cpp` |
| DPF PIDs | Opel Astra J, A17DTR diesel engine | `DPF_DIRT_LEVEL`, `DPF_KMS_SINCE` and `DPF_REGEN_STATUS` are specific to the manufacturer. Other cars use other codes, or do not have them | `src/ELM327Manager.cpp` |

Have you tried it on something else? [Open an issue](https://github.com/luca86r/obd2-car-monitor/issues) with the board, the display, the dongle, the car and what worked or did not: it helps the next person, even if everything worked. Pull requests that add other hardware are welcome, as long as the one above keeps working.

## 🖥️ 8. Demo of the screens
Shows every screen on the real display, with made-up values and without a car: `pio run -e demo -t upload`.
Click for the next screen, double click for the previous one, long press to start the automatic sequence again. To go back to the normal firmware: `pio run -t upload`.

## 🧪 9. Tests
The firmware can be tested on a computer, without the hardware, against a simulated dongle and car: `pio test -e native`.
See [test/README.md](https://github.com/luca86r/obd2-car-monitor/blob/master/test/README.md)
