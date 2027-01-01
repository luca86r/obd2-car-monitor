# Tests

```sh
pio test -e native                    # everything, about 25 seconds
pio test -e native -f test_firmware   # one suite
```

Clang is required: on a Mac it comes with the Xcode command line tools. The firmware is compiled for the computer and connected to a simulated ESP32, OBD2 dongle and car. Time is virtual, so five minutes in the car take an instant.

| Suite | What it covers |
|---|---|
| `test_elm327` | Reading and decoding of PIDs and trouble codes, with the real ELMduino library |
| `test_screens` | Every screen, compared with the images in `screens/` |
| `test_demo` | The demo: every screen in turn, and the button |
| `test_firmware` | The whole firmware: button, modes, DPF regeneration, trouble codes, reconnection, saved preferences |
| `test_setup` | The setup from the web page: entering and leaving it, its requests, the firmware update, what the settings change |

`support/` holds the simulator (`DeviceSim`) and the helpers. GitHub Actions runs the tests and builds the firmware on every pull request and on every push to `master`.

- **A test is "skipped":** it describes a known bug that is still open. When the bug is fixed the test fails, as a reminder to replace `knownBug()` with `boot()`.
- **A screen changed on purpose:** run `UPDATE_SCREENS=1 pio test -e native -f test_screens` and look at the new images before committing them.
- **The data for the setup page changed** (`web/example.json`): run `UPDATE_SCREENS=1 pio test -e native -f test_setup`. After a failure, the actual screens are in `.pio/screens`.

## To check in the car before a release

The simulator does not cover real Bluetooth and Wi-Fi, the timing of a real dongle, the two cores running truly in parallel, or the physical display.

1. First start with the saved pairing erased (`pio run -t erase`, then upload): the dongle is found and the battery voltage appears.
2. Switch off and on again: it reconnects without a new search and shows the last screen used.
3. Engine running: RPM, coolant temperature and manifold pressure are plausible and follow the car.
4. Unplug the dongle for a minute and plug it back in: the connection screen appears, then the values return.
5. Trouble codes: the list matches the one of another OBD2 reader, ideally with two or more codes stored.
6. During a DPF regeneration: the progress and the filter level stay on the display. When it ends, check that the title is right and that "DPF last" starts again from zero only after a complete one.
7. Setup: hold the button for 5 seconds, scan the QR code with an Android phone and with an iPhone, change a screen, save. The device restarts, reconnects and shows the change.
8. Leave it running for at least 30 minutes: no restarts, no frozen screen.
