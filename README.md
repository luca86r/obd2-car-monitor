# OBD2 Car Monitor

[![Tests](https://github.com/luca86r/obd2-car-monitor/actions/workflows/tests.yml/badge.svg?branch=master)](https://github.com/luca86r/obd2-car-monitor/actions/workflows/tests.yml?query=branch%3Amaster)
[![Firmware build](https://github.com/luca86r/obd2-car-monitor/actions/workflows/firmware.yml/badge.svg?branch=master)](https://github.com/luca86r/obd2-car-monitor/actions/workflows/firmware.yml?query=branch%3Amaster)
[![Built with PlatformIO](https://img.shields.io/badge/built%20with-PlatformIO-orange)](https://platformio.org)
[![License: GPL v3](https://img.shields.io/badge/license-GPLv3-blue)](LICENSE)

<p align="center">
  <img src="test/screens/A1_splash.png" width="512" alt="Start screen: OBD2 car monitor, inside an arc">
</p>

A small display for your dashboard that shows what the car does not tell you: battery voltage, temperatures, manifold pressure, EGR, trouble codes and, on a diesel, **when the particulate filter (DPF) is being cleaned**, so that you do not switch the engine off halfway.

It is made of an **ESP32**, a 128x64 display and one button. It reads the car through a Bluetooth OBD2 dongle (ELM327). While you drive it needs neither a phone nor the internet; the phone is only for choosing what to show, from a web page on the device.

| <img src="test/screens/G1_arc.png" width="256" alt="Manifold pressure as an arc"> | <img src="test/screens/S2_chart.png" width="256" alt="Chart of the manifold pressure"> | <img src="test/screens/M4_four_values.png" width="256" alt="Coolant, oil, battery and manifold pressure together"> |
|:---:|:---:|:---:|
| One value, as an arc or a number | Chart of the last minute | Up to four values together |
| <img src="test/screens/R1_progress.png" width="256" alt="DPF cleaning at 45%, filter level 62%"> | <img src="test/screens/F1_done.png" width="256" alt="Cleaning done, filter level from 82% to 18%"> | <img src="test/screens/D1_code.png" width="256" alt="Trouble code P2002, powertrain"> |
| DPF cleaning in progress | Its result | Trouble codes |

> [!IMPORTANT]
> The code is written for one specific set of hardware, the only one it has been tried on: an ESP32 DevKitC v1, a 128x64 SSD1306 display, a vGate vLinker MC+ dongle and an Opel Astra J (A17DTR). See it as a working example, not as a list of requirements: other boards, dongles and cars are welcome. [Using different hardware](#-using-different-hardware) explains what may need to change.

- [Features](#-features)
- [Getting started](#-getting-started)
- [Working modes](#-working-modes)
- [Setup from the phone](#-setup-from-the-phone)
- [Supported PIDs](#-supported-pids)
- [Using different hardware](#-using-different-hardware)
- [Development](#-development)
- [Contributing](#-contributing)
- [License](#-license)

## 📄 Features
* Finds the OBD2 dongle by its Bluetooth name, and reconnects by itself if the connection is lost
* Reads standard PIDs and some specific to the manufacturer, such as those of the DPF
* Fast: reads only the values that are needed at the moment
* Shows the progress of a DPF regeneration while it runs, and its result when it ends
* Shows the trouble codes stored by the car, and a "!" on the other screens when there are any
* Screens with one to four values, as a number, an arc or a chart of the last minute
* Manual, loop and automatic mode. The last screen or mode is remembered
* Setup and firmware update from the phone, through a web page on the device
* Starts with the car, if the USB socket is powered only when the ignition is on

## 🚀 Getting started

### 1. Get the parts
* ESP32 (ESP-WROOM-32) DevKitC v1
* SSD1306 display, 128x64 pixels, I2C
* Mini push button
* OBD2 Bluetooth dongle with an ELM327 or ELM329 chip. It must support **Bluetooth Classic**: dongles with only BLE (Bluetooth Low Energy) do not work. Tried with the [vGate vLinker MC+](https://www.vgatemall.com/products-detail/i-5/)
* 3D printed case, for example [this one](https://www.thingiverse.com/thing:5171826)

If yours are different, read [Using different hardware](#-using-different-hardware) first.

### 2. Connect them

| Part | Pin | ESP32 |
|---|---|---|
| Display | VDD | 3V3 |
| Display | GND | GND |
| Display | SCK (SCL) | GPIO 22 |
| Display | SDA | GPIO 21 |
| Button | one side | GPIO 13 |
| Button | other side | GND |

<details>
<summary>Wiring diagram</summary>

![Wiring of the display and the button](sketch-fritzing.jpg)

[Fritzing](https://fritzing.org/) project: [sketch-fritzing.fzz](sketch-fritzing.fzz)
</details>

### 3. Upload the firmware
Connect the board to the computer with a USB cable that also carries data. If the board is not found, install the driver of its USB chip, usually CP210x or CH340.

**Ready-made**, if your hardware is the one above:
1. Download the file ending in `-install.bin` from the [latest release](https://github.com/luca86r/obd2-car-monitor/releases/latest).
2. Write it at the address `0x0`, in one of these ways:
   * from the browser (Chrome or Edge on a computer), with [esptool-js](https://espressif.github.io/esptool-js/): press "Connect", choose the board, set the flash address to `0x0`, choose the file and press "Program"
   * from the command line, with [esptool](https://docs.espressif.com/projects/esptool/en/latest/esp32/installation.html): `esptool write-flash 0x0 <downloaded file>`

This file erases the settings saved on the board. To keep them, [update from the phone](#-setup-from-the-phone).

**From the source code**, to change something:
1. Install [Visual Studio Code](https://code.visualstudio.com/) with the [PlatformIO extension](https://platformio.org/install/ide?install=vscode), or only the [PlatformIO command line](https://docs.platformio.org/en/latest/core/installation/index.html).
2. Download this project:
   ```sh
   git clone https://github.com/luca86r/obd2-car-monitor.git
   ```
3. Open the folder in Visual Studio Code and press the "Upload" arrow in the bar at the bottom, or run this in the folder:
   ```sh
   pio run -t upload
   ```
   The first time it also downloads the compiler and the libraries.

To see all the screens before going to the car, try the [demo](#demo-of-the-screens).

### 4. First start in the car
1. Plug the dongle into the OBD2 socket of the car and switch the ignition on.
2. Power the board from a USB socket.
3. If your dongle is not called "vLinker MC-Android", write its name in the [setup page](#-setup-from-the-phone), under "Device". It is the name that a phone shows when it searches for Bluetooth devices.
4. The device finds the dongle, remembers it and shows the battery voltage.

## 🚘 Working modes

| Button | What it does |
|---|---|
| Press | Next screen |
| Double press | Previous screen |
| Hold until the letter "A" appears | Automatic mode on or off |
| Hold for 5 seconds | [Setup from the phone](#-setup-from-the-phone) |

### Manual
Shows the screen chosen with the button. After the last one comes the screen of the trouble codes, where each press shows the next code.

### Loop
Shows the screens one after the other. The letter "L" is displayed while it is on.

To start it, go to the trouble codes, after the last screen ("RPM" on a new device), and keep pressing until after the last code. Press once to stop it.

### Automatic
Chooses what to show by itself. The letter "A" is displayed while it is on. The first rule that applies wins:
1. For 10 seconds after the engine stops: the EGR error
2. With the engine off, and for the first 30 seconds: the battery voltage
3. With the DPF level at 80% or more: the DPF level
4. With the engine running and the coolant below 65 °C: the coolant temperature
5. Otherwise: the last screen chosen with the button

Each rule can be changed or switched off from the [setup page](#-setup-from-the-phone).

### DPF regeneration
Starts by itself in any mode when the car begins to clean the filter. The display shows the progress, the filter level and the time elapsed. When it ends, it shows for 15 seconds the filter level before and after, with one of these titles:
* "CLEANING DONE": the kilometers since the last regeneration started again from zero
* "STOPPED AT ...%": they did not, or the engine was switched off
* "CLEANING OVER": it is not possible to tell

Then the previous screen or mode comes back.

It uses PIDs specific to the manufacturer, see [Using different hardware](#-using-different-hardware).

## 📱 Setup from the phone

<img src="docs/setup-page.png" width="260" align="right" alt="The setup page, with the preview of a screen and the list of the screens">

1. Hold the button for 5 seconds, even while the device is searching for the dongle. It restarts and creates the Wi-Fi network "OBD2-SETUP".
2. Scan the QR code on the display with the camera of the phone, or type the password shown. It changes every time.
3. The phone offers to open the page. If it does not, open `http://192.168.4.1` in the browser. No internet connection is needed; if the phone asks, stay connected to this network.
4. Choose the screens, the modes and the name of the OBD2 dongle, then press "Save and restart".

The car is not read during the setup, because Bluetooth is off. To go back without saving press the button; it also ends by itself after 5 minutes with no phone connected.

**Firmware update.** Download the file ending in `-update.bin` from the [latest release](https://github.com/luca86r/obd2-car-monitor/releases/latest) before joining the network of the device, then choose it in the page, under "Device". If you build the firmware yourself the file is `.pio/build/esp32dev/firmware.bin`. The settings are kept. Some phones do not allow choosing a file in the window that opens by itself: use the browser.

**Updating from a version without the setup page (1.1.0 or older).** The first time [upload it with the cable](#3-upload-the-firmware), because the memory is divided differently. With `pio run -t upload` the saved dongle is kept.

<br clear="right">

## 📊 Supported PIDs
They are defined in [ELM327Manager.h](src/ELM327Manager.h). Those starting with `DPF_` are specific to the manufacturer, the others are standard, but each car supports only some of them.

| **id** | **Name** | **Description** | **Unit** | **Decimals** | **Minimum** | **Maximum** | **Read delay in ms** |
|---|---|---|---|---:|---:|---:|---:|
| BATTERY_VOLTAGE | Battery | Battery voltage | Volt | 2 | 10 | 15.5 | 1000 |
| COMMANDEDEGR | Cmd EGR | Commanded EGR | Percentage | 2 | 0 | 100 | 0 |
| EGRERROR | EGR Error | EGR Error | Percentage | 2 | -101 | 101 | 0 |
| MANIFOLDPRESSURE | Manifold | Manifold pressure | Bar | 2 | 0 | 1.6 | 0 |
| DPF_DIRT_LEVEL | DPF level | DPF level | Percentage | 0 | 0 | 100 | 10000 |
| DPF_KMS_SINCE | DPF last | Km since last DPF regeneration | Kilometer | 0 | 0 | 500 | 10000 |
| DPF_REGEN_STATUS | DPF Regen. | DPF regeneration progress | Percentage | 0 | 0 | 100 | 5000 |
| ENG_COOLANT_TEMP | ECT | Engine Coolant Temperature | Celsius | 0 | -20 | 120 | 1000 |
| OIL_TEMP | Oil | Engine oil temperature | Celsius | 0 | -20 | 120 | 1000 |
| CAT_TEMP_B1S1 | B1 S1 | Catalyst temperature, Bank 1, Sensor 1 | Celsius | 0 | -20 | 800 | 1000 |
| CAT_TEMP_B1S2 | B1 S2 | Catalyst temperature, Bank 1, Sensor 2 | Celsius | 0 | -20 | 800 | 1000 |
| CAT_TEMP_B2S1 | B2 S1 | Catalyst temperature, Bank 2, Sensor 1 | Celsius | 0 | -20 | 800 | 1000 |
| CAT_TEMP_B2S2 | B2 S2 | Catalyst temperature, Bank 2, Sensor 2 | Celsius | 0 | -20 | 800 | 1000 |
| ENG_LOAD | Load | Engine load | Percentage | 0 | 0 | 100 | 500 |
| ENG_RPM | RPM | Engine RPM | - | 0 | 0 | 6000 | 500 |

The minimum and the maximum are the limits of bars, arcs and charts, not those of the value. A delay of 0 means as often as possible.

## 🧩 Using different hardware
This is what the code takes for granted today, and where to look if your hardware is different. Nothing outside the "Tried with" column has been tested yet.

| | **Tried with** | **What the code expects** | **Where to change it** |
|---|---|---|---|
| Board | ESP32 DevKitC v1 (ESP32-D0WDQ6, 4 MB of flash, no PSRAM) | An original ESP32 with at least 4 MB of flash. The ESP32-S2, S3, C3 and C6 cannot work: they have no Bluetooth Classic | `platformio.ini` |
| Display | SSD1306, 128x64, I2C | I2C address `0x3C`, SDA on GPIO 21 and SCL on GPIO 22. The screens are drawn for 128x64 pixels in one color. Displays with another controller, such as the SH1106, need another library | `src/main.cpp`, `src/Screens.cpp` |
| Button | Push button between GPIO 13 and GND | The internal pull-up is used, no resistor needed | `BUTTON_MAIN` in `src/main.cpp` |
| OBD2 dongle | vGate vLinker MC+ | ELM327 commands over Bluetooth Classic. It is searched by name, "vLinker MC-Android" on a new device | [Setup page](#-setup-from-the-phone), no need to change the code |
| Car | Opel Astra J, A17DTR diesel engine | CAN bus, with the engine control unit at the address `7E0` | `src/ELM327Manager.cpp` |
| DPF PIDs | Opel Astra J, A17DTR diesel engine | `DPF_DIRT_LEVEL`, `DPF_KMS_SINCE` and `DPF_REGEN_STATUS` are specific to the manufacturer. Other cars use other codes, or do not have them | `src/ELM327Manager.cpp` |

Have you tried it on something else? See [Contributing](#-contributing).

## 🧪 Development

### Tests
The firmware can be tested on a computer, without the hardware, against a simulated dongle and car. The same tests run on GitHub at every change.

```sh
pio test -e native
```

See [test/README.md](test/README.md). For the setup page see [web/README.md](web/README.md).

### Demo of the screens
Shows every screen on the real display, with made-up values and without a car:

```sh
pio run -e demo -t upload
```

Press for the next screen, double press for the previous one, hold to start the automatic sequence again. To go back to the normal firmware: `pio run -t upload`.

## 🤝 Contributing
* **Tried it on other hardware?** [Open an issue](https://github.com/luca86r/obd2-car-monitor/issues) with the board, the display, the dongle, the car and what worked or did not. It helps the next person, even if everything worked.
* **Want to add a car, a display or a PID?** Pull requests are welcome, as long as the hardware above keeps working.

## 📜 License
[GNU General Public License v3.0](LICENSE)
