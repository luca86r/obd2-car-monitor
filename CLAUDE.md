# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

ESP32 firmware (PlatformIO, Arduino framework, C++) that connects to an ELM327 OBD2 dongle over Bluetooth Classic and shows car PIDs and trouble codes on a 128x64 SSD1306 OLED, controlled by one button. The repository is public, for people with other boards, dongles and cars too.

## Commands

If `pio` is not on PATH, the PlatformIO extension of VS Code installs it in `~/.platformio/penv/bin/pio`.

```sh
pio run                   # build (env: esp32dev)
pio run -t upload         # flash
pio device monitor        # serial, 115200 baud
pio test -e native        # all tests, on the computer
pio test -e native -f test_firmware   # one suite
```

`pio run -e demo -t upload` flashes `demo/main.cpp` instead of the firmware: every screen in turn on the real display, with made-up values and no Bluetooth.

There is no linter. CI (`.github/workflows/`) runs the tests and builds the firmware, with and without `DEBUG_MODE`, and the demo.

To release, push a tag such as `1.2.0`: `release.yml` builds the files and leaves a draft release, to publish after adding the notes. Never upload files built on your own computer, they contain its paths.

### Tests

The `native` environment compiles `src/` unmodified against `test/support/DeviceSim`, a simulated ESP32, ELM327 dongle, car and SSD1306 panel; see `test/README.md`.

- Every scenario runs in a forked process through `boot()`, so firmware globals start fresh. Reuse a `FlashChip` across `boot()` calls to simulate a power cycle.
- FreeRTOS tasks are threads that run one at a time on a virtual clock. Task switches happen at every branch of `src/` through `-fsanitize-coverage`, so busy loops work, but true parallelism between cores is not simulated.
- `knownBug()` marks tests of open bugs: reported as skipped, and failing once the bug is fixed.
- Calculations in `Screens.cpp` take no virtual time (`test/support/not_timed.txt`). Look for large numbers with `valueShows()`, for small text with `screenShows()`.
- To run a single test, comment out the other `RUN_TEST` lines; PlatformIO filters only by suite.
- `UPDATE_SCREENS=1` rewrites the reference images in `test/screens`; look at them before accepting.

For serial debug output, uncomment `DEBUG_MODE` in `src/config.h`. Log with the `DBG_*` macros defined there rather than `Serial`, so that logging compiles out: flash is at about 86% of a `min_spiffs.csv` slot.

### Platform version

`platformio.ini` pins `espressif32@6.13.0` (Arduino core 2.0.17) on purpose. `BluetoothManager.cpp` needs the `BluetoothSerial` API of that core (`BTScanResults`, `getChannels`, `esp_spp_sec_t`, `connected(timeout)`); with `espressif32` 9.0.0 (Arduino core 4.0.0) the build fails on those names. Upgrading the platform means porting that file.

## Hardware

The only hardware tried so far is one ESP32 DevKitC v1, one 128x64 SSD1306, one vLinker MC+ dongle and an Opel Astra J (A17DTR). It is a use case, not a requirement:

- Do not present what was seen on it as true for every board, dongle or car. Say what was tested and what is an assumption.
- A new assumption about the hardware goes in the table "Using different hardware" of the README, and better still in `src/config.h` or in the setup page than in the middle of the code.
- Support for other hardware must leave this one working.

## Architecture

In setup mode none of what follows runs. Holding the button for 5 seconds saves a flag and restarts; `setup()` then creates only `WebSetup` (Wi-Fi access point, web server, firmware update). Never start Wi-Fi in the normal mode: together with Bluetooth the board crashes for lack of memory. The page is in `web/` (see `web/README.md`) and is compiled in by `web/embed.py`; it must work without internet.

`Settings` (screens, loop, automatic rules, dongle name) is saved as JSON and read once at the start. Changing it always goes through a restart, so the tasks can read it without care.

`main.cpp` holds all the mode and navigation logic and wires together three managers: `BluetoothManager` (discovery by the dongle name in the settings, reconnection by the MAC saved in NVS), `ELM327Manager` (PID and DTC reads, PID metadata) and `Screens` (drawing only). Tunables live in `src/config.h`.

### Two cores, no locks

- `loop()` (core 1) handles the button, the Bluetooth/ELM connection state and drawing. `LOOP_DELAY` throttles only the connection part; drawing runs on every iteration.
- `taskReadDataFromELM327` (core 0) is the only code that queries the ELM327 once it is initialized. It is created on connection and deleted on disconnection.
- `taskLoadingAnimation` (core 0) draws while `isLoading` is true; `loop()` draws only while it is false. This is what keeps two tasks from using the display at once.

The tasks share data through `volatile` fields (`PidObj::fValue`, `dtcCount`), without mutexes.

### Reads are driven by what is displayed

`getDataForPID()` returns the cached value and also marks the PID as wanted. The reader task polls only PIDs requested in the last `READ_ELM327_DATA_GET_LIMIT_MS`, each no more often than its `minReadDelayMs`. Consequences:

- A PID that nobody asks for is never refreshed. Logic that depends on a PID must keep calling `getDataForPID()`.
- `nextPidToRead()` spins until some PID is wanted. `displayData()` always requests `DPF_REGEN_STATUS`, both to detect a regeneration and, in effect, to keep that loop from spinning forever on screens with no PID, such as the DTC one.

ELMduino PID calls are non-blocking: `readAllData()` advances the query for `currentReadingPid` and moves on only when `nb_rx_state` is no longer `ELM_GETTING_MSG`. DTC reads are blocking and run in the reader task on connection and then every `DTC_CHECK_INTERVAL_MS`, or after `DTC_RETRY_INTERVAL_MS` if they fail. They must start only between two PID queries, which `isDtcReadDue()` checks: a command sent while another is pending aborts it. `parseDTCCodes()` replaces the ELMduino parser, which skips half of the codes on CAN.

`PID_NO_VALUE` is NaN: check it with `isnan()`, never with `==`. A PID loses its value only after `PID_MAX_FAILED_READS` failed reads in a row, so that one missed reading does not look like a stopped engine or a finished regeneration.

Only the button saves the current screen to NVS; the loop rotation does not, to avoid a flash write every few seconds.

### PIDs and screens

The `managed_pids` enum value is the index into `pidDefs`. To add a PID, update the enum, `MANAGED_PIDS_COUNT`, the `pidDefs` row at the same position, the `switch` in `readAllData()`, `PID_KEYS` in `Settings.cpp`, `PIDS` in `web/screens.js` and the README table, then regenerate `web/example.json` (`UPDATE_SCREENS=1`, suite `test_setup`). The keys are saved in the settings of the users: never rename them.

Navigation goes through `settings.screens`, not through the PIDs. `currentScreen` equal to `settings.screenCount` is the trouble code screen, always the last one.

A PID with a chart (S2) is read in the background too, through `getDataInBackgroundForPID()`, at most about twice a second so as not to slow down the screen in use.

The setup hold is checked by whoever is drawing (`displaySetupHold()`), because `loop()` blocks for many seconds while searching for the dongle.

`displayData()` decides what to show, in this order: DPF regeneration and its result (`displayRegeneration()`), then loop rotation or auto-mode rules, then the selected screen. Loop mode is entered by clicking past the last DTC.

`RegenerationMonitor` works out how a regeneration ended, because the car only says that the progress went back to zero: done if `DPF_KMS_SINCE` went down, stopped if it did not or if the engine is off, otherwise unknown. That the kilometers restart only after a complete regeneration is an assumption still to be checked in the car.

The loading task starts in `setup()`, not in `loop()`: the first `isConnected()` blocks for 3 seconds, which would hide the splash.

Manufacturer-specific PIDs (DPF) use service `0x22` via `processPID()` and rely on the `AT SH 7E0` header set in `checkOrInit()`. Formulas for more candidates are in the comment at the end of `ELM327Manager.cpp`.

### Screens

`Screens` takes plain values (`ScreenValue`, NaN when missing), not PIDs. Every screen has a code (S1, G1, M4, R1...) shared with the prototypes, the demo and the images in `test/screens`. `web/screens.js` draws the same screens for the setup page: a change to one has to be made in both.

The loop, auto and trouble code badges come from `ScreenStatus`, and each kind of screen has its own place for them. The trouble code screens omit the "!" badge on purpose, and the regeneration result shows none.

## Conventions

- Everything is in English: code, comments, commits, documentation and every text users see.
- `CLAUDE.local.md` is for notes on your own computer and hardware, and is ignored by git. Keep this file valid for everyone.
- `scripts/ralph/` holds the user stories (`prd.json`) and work log (`progress.txt`) of an earlier agent-driven feature. Its "Codebase Patterns" section is worth reading before changing DTC code.
