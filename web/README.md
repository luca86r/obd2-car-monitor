# Setup page

The device serves this page in setup mode, see `src/WebSetup.cpp`. It has to work without internet, so everything is in these files: no external fonts, scripts or images.

| File | What it is |
|---|---|
| `index.html` | The page |
| `screens.js` | The screens of `src/Screens.cpp` drawn in the browser, for the previews |
| `fonts.js` | The fonts of the display |
| `embed.py` | Joins the files, compresses them and puts them into the firmware at each build |
| `preview.py` | Opens the page on the computer, without the device: `python3 web/preview.py` |
| `example.json` | The answer of the device used by the preview, checked by `test_setup` |

- `GET /api/settings`: settings, default settings and PIDs.
- `POST /api/settings`: saves the settings and restarts. With `?forget=1` it also forgets the saved dongle.
- `POST /api/update`: installs a firmware and restarts.

The `POST` requests need the header `X-Setup: 1`, which other sites cannot send.

The names of the PIDs and the limits of the values are in `src/Settings.cpp`. When a PID or a layout is added there, add it here too.
