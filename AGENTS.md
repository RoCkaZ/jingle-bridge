# AGENTS.md: guide for AI coding assistants

This file is for AI agents (Cursor, Claude Code, Codex, Copilot, Gemini, …) helping someone who
has an **assembled jingle-bridge Christmas-lights controller** and wants to change its light
show, settings or firmware. The user may not be technical. Use the exact commands here instead of
inventing your own workflow. Do not assume Windows: commands are given for **macOS, Linux and
Windows**.

Read [`README.md`](README.md) first for what the device is and how it is wired.

## 1. Pick the right path

| The user wants to… | Do this | Needs a build? |
|---|---|---|
| Change the light show (effects, order, timing, colours, brightness) | [Path A](#path-a-change-the-light-show-no-build): write a sequence JSON file and upload it | **No** |
| Change Wi‑Fi, hardware brightness limit, brightness curve, colour swap, slider ranges | Web page **Settings** tab, or the [HTTP API](docs/API.md) | No |
| Install a ready-made firmware version | Upload `releases/<ver>/firmware-<ver>.bin` ([§6](#6-flash-over-wi-fi-preferred)) | No |
| Change behaviour: new effect, button logic, web page, bug fix | [Path B](#path-b-change-the-firmware): edit code, build, flash over Wi‑Fi | **Yes** |
| Find out why it restarted or misbehaves | `GET /api/status` → `crashLog`, `resetReason`; serial console ([§8](#8-serial-console-optional)) | No |

Prefer Path A whenever it can do what the user asked. It cannot break the firmware.

## 2. Facts about this project

| Item | Value |
|---|---|
| Board | DFRobot Beetle ESP32 (DFR0575), classic ESP32, 16 MB flash, CH340 USB-serial |
| Framework | Arduino-ESP32 core 4.x via **PlatformIO** (`platform = espressif32 @ 9.0.0`, pinned) |
| Library | ArduinoJson 7.4.3 (pinned) |
| PlatformIO environment | `beetle_esp32` (the only one) |
| Build output | `.pio/build/beetle_esp32/firmware.bin` (≈1.2 MB) |
| Firmware version string | `FIRMWARE_VERSION` in `include/config.h`; reported as `fw` by `GET /api/status` |
| Web UI / API | port 80; `http://xmas.local/`, `http://<ip>/`, or `http://192.168.4.1/` on the hotspot |
| Setup hotspot | SSID `xmas.net`, password from `AP_PASSWORD` in `include/config.h` (default `siw-zeek-falk`) |
| OTA endpoint | `POST /api/ota`, multipart field `firmware` |
| Serial console | 115200 baud |

## 3. Reach the controller

Ask the user to make sure the lights are powered. Then find the address, in this order:

1. Try `http://xmas.local/api/status` (works when the controller has joined the user's Wi‑Fi and the
   OS supports mDNS: macOS and Linux with Avahi, Windows 10+ usually).
   - macOS: `ping -c1 xmas.local` · Linux: `avahi-resolve -n xmas.local` or `ping -c1 xmas.local`
     · Windows: `ping -n 1 xmas.local`
2. Ask the user for the IP. They can find it in the router's device list, or on the web page's
   **Settings** tab under "This controller's own Wi‑Fi" (it shows `Home Wi‑Fi: connected — http://<ip>/`).
3. **Hotspot fallback:** ask the user to **hold the box button while powering the controller on**.
   The lights blink 3 times. Then connect the computer to Wi‑Fi `xmas.net` with the password
   above. The controller is then at `192.168.4.1`. If the controller is already on the home
   network, the hotspot can also be turned on from the web page Settings tab (`POST /api/ap`).
   Ordinary button presses do not start the hotspot. The hotspot turns itself off after 10 minutes
   without a connected device, or 15 minutes without requests.

Confirm with:

```sh
curl -s http://<host>/api/status          # macOS / Linux / Windows 10+ (curl.exe is built in)
```
```powershell
Invoke-RestMethod http://<host>/api/status   # Windows PowerShell alternative
```

The `fw` field is the running firmware version.

**Send one request at a time.** The controller's web server handles requests one by one. Parallel
requests may time out.

## Path A: change the light show (no build)

Everything is in [`docs/SEQUENCE_JSON.md`](docs/SEQUENCE_JSON.md): the format, every effect and
setting with ranges, error messages, and commands for each OS. Short version:

1. Download the current show: `curl -s "http://<host>/api/sequence?pretty=1" -o show.json`
2. Edit `show.json`, or write a new one (examples in [`docs/examples/`](docs/examples/)).
3. Check it: `curl -s -X POST -H "Content-Type: application/json" --data-binary @show.json "http://<host>/api/sequence?check=1"`.
   Fix every entry in `errors` and review the `warnings`.
4. Try it without saving (omit `?check=1`), let the user look at the lights, then save with `?save=1`.
   Or have the user press **Save to memory** on the web page.

Tell the user: a show loaded **without** `?save=1` disappears at the next power cut.

## Path B: change the firmware

### 4. Install the toolchain (once)

You need **Python 3.9+** and **PlatformIO Core 6.x**. You do **not** need the Arduino IDE, ESP-IDF or
a separate compiler. PlatformIO downloads the exact ESP32 toolchain pinned in `platformio.ini` on
the first build (several hundred MB into `~/.platformio`).

**macOS**
```sh
brew install platformio          # with Homebrew; or:  brew install pipx && pipx install platformio
pio --version
```

**Linux (Debian/Ubuntu; similar elsewhere)**
```sh
sudo apt update && sudo apt install -y python3 python3-venv pipx
pipx install platformio && pipx ensurepath     # then open a new terminal
pio --version
# Only needed for USB flashing:
curl -fsSL https://raw.githubusercontent.com/platformio/platformio-core/develop/platformio/assets/system/99-platformio-udev.rules | sudo tee /etc/udev/rules.d/99-platformio-udev.rules
sudo udevadm control --reload-rules && sudo udevadm trigger
sudo usermod -aG dialout "$USER"               # Arch/Manjaro: uucp. Log out and back in afterwards.
```
On Ubuntu, the `brltty` package can grab CH340 USB-serial adapters. If the port vanishes right
after plugging in, run `sudo apt remove brltty`.

**Windows (PowerShell)**
```powershell
winget install Python.Python.3.12        # if Python is missing; then open a new terminal
py -m pip install --user platformio
py -m platformio --version
```

**Any OS, if `pio` is not on PATH:** every `pio …` command below also works as
`python3 -m platformio …` (Windows: `py -m platformio …`). The official installer
(`python3 get-platformio.py` from https://github.com/platformio/platformio-core-installer) puts
`pio` in `~/.platformio/penv/bin/` (Windows: `%USERPROFILE%\.platformio\penv\Scripts\`).

Avoid `sudo pip install`. On newer Debian or Ubuntu, plain `pip install --user` is blocked
(PEP 668), so use `pipx`.

### 5. Build

Run from the repository root:

```sh
pio run -e beetle_esp32
```

A good build ends with `[SUCCESS]` and prints about `RAM: 18.6%` and `Flash: 18.8%` (for 2.1.3).
The file to upload is `.pio/build/beetle_esp32/firmware.bin`. There are no unit tests. The build
plus the on-device checks in §7 are the test.

Before building a change, bump `FIRMWARE_VERSION` in `include/config.h` (e.g. `2.0.0` → `2.0.1`).
That way you can confirm afterwards that the new firmware is running.

### 6. Flash over Wi‑Fi (preferred)

The box does not need opening. The controller has two firmware slots. A failed or interrupted
upload leaves the old firmware running.

```sh
python3 tools/ota_upload.py <host> .pio/build/beetle_esp32/firmware.bin     # Windows: py tools/ota_upload.py …
```

Expected output: `200: OK — rebooting`. The controller restarts (lights go dark for about 5–10 s).
Alternatives: `curl -F "firmware=@.pio/build/beetle_esp32/firmware.bin" http://<host>/api/ota`, or
the web page's **Settings → Update software**. `tools/ota_upload.py` needs only the Python standard
library. With only a file argument, it defaults to the hotspot address `192.168.4.1`.

Over-the-air updates keep the saved show, Wi‑Fi, hardware limit, brightness curve and crash log. They cannot change
the partition table (`board_build.partitions`); that needs USB.

### 6b. Flash over USB (only if Wi‑Fi flashing is impossible)

Use this when the firmware no longer joins Wi‑Fi, the partition table changed, or the board is
new. The box must be opened to reach the Beetle's USB port.

1. **Unplug the 36 V power supply first.** The board then runs from USB alone; the lights stay dark.
2. Connect USB. The port is `/dev/ttyUSB0` on Linux, `/dev/cu.usbserial-*` or
   `/dev/cu.wchusbserial*` on macOS, and `COMx` on Windows. List ports with `pio device list`.
   Recent macOS, Linux and Windows include the CH340 driver. If no port appears, install the
   WCH CH34x driver.
3. `pio run -e beetle_esp32 -t upload` (add `--upload-port <port>` if several devices are connected).

USB upload also keeps saved settings. **Never run `pio run -t erase`** unless the user explicitly
wants a full wipe: it deletes Wi‑Fi settings, the saved show and the crash log.

### 7. After flashing: check it works

1. `GET /api/status` answers and `fw` equals the new version. Wait about 15 s after the upload,
   and retry a few times.
2. `crashLog` has no new entry, and `resetReason` is `software` (normal after an update).
3. `GET /api/sequence` returns the user's show unchanged.
4. Every file in `docs/examples/` passes `POST /api/sequence?check=1` (do not apply them).
5. Open `http://<host>/` in a browser: both tabs load and the playing entry is highlighted.
6. Ask the user to confirm on the real lights, and to test the button if you touched button,
   effect or power code.

If the new firmware misbehaves, flash the previous `releases/<ver>/firmware-<ver>.bin` the same way.

### 8. Serial console (optional)

`pio device monitor -b 115200` (USB connected). At start-up it prints the firmware version, Wi‑Fi
status, IP and hotspot state.

## 9. Code map

| File | Responsibility |
|---|---|
| `include/config.h` | Pins, PWM frequency, timings, hotspot name and password, limits, `FIRMWARE_VERSION`. |
| `src/main.cpp` | `setup()` start-up order; `loop()` calls each module; button → action mapping. |
| `src/bipolar_pwm.cpp` | Hardware LEDC bipolar PWM (yellow on IN1, white on IN2, no overlap). **Safety-critical.** |
| `src/hbridge.cpp` | SLEEP pin: driver enable/disable. |
| `src/button.cpp` | Debounce, short, double (400 ms) and long (2 s) press detection. |
| `include/effect_meta.h` | **Effect catalogue:** type keys, names, every parameter's key, label, unit, help text, range, step and default. Single source of truth for the UI, API, file format and validation. |
| `src/effect.cpp` | Playback engine: `renderEffect()` (one `case` per type), sequence advance, fades, solo, power, brightness/mix scaling. |
| `src/sequence.cpp` | The sequence in RAM, editing operations, JSON export/import and validation, saving (`/seq.json` on LittleFS), button-mode memory, slider limits. |
| `src/web_ui.cpp` | HTTP routes ([docs/API.md](docs/API.md)), OTA. |
| `include/web_page.h` | The whole web page (HTML/CSS/JS) as one C++ raw string. No build step and no external files or CDNs: the hotspot has no internet. |
| `src/wifi_ctrl.cpp` | Home Wi‑Fi, setup hotspot and its timeouts, mDNS `xmas.local`, clock sync. |
| `src/settings.cpp` | Wi‑Fi and hardware settings in NVS (including the brightness curve). |
| `src/crash_log.cpp` | Crash log and the restart snapshot. |
| `tools/ota_upload.py` | Over-the-air upload script. |

Storage on the controller: the show is in LittleFS `/seq.json`. NVS namespaces are `xmasseq` (button
mode, slider limits), `xmaswifi`, `xmasshow` (hardware limit, colour swap) and `xmascrash2`.

## 10. Rules: don't break these

1. **PWM safety.** Keep the bipolar PWM in hardware (LEDC, one timer, channel B starting where A
   ends). Never generate yellow and white as two independent free-running PWMs. Keep
   *yellow + white ≤ 100 %* and keep applying `maxDutyPercent`. Don't raise
   `DEFAULT_MAX_DUTY_PERCENT` or remove the limit without the user's explicit agreement.
2. **Start-up order** in `setup()`: SLEEP low, PWM configured with outputs low, then enable the
   driver, wait at least 2 ms, then start effects.
3. **Non-blocking loop.** No `delay()` or long work in `loop()` or effect code: the button, web
   server and watchdog depend on it. Effects compute their output from time (`now`), not by sleeping.
4. **Web server is single-threaded.** Keep responses small. The page sends requests one by one
   through its `api()` / `post()` helpers (`httpChain`), so new page code must use them too.
   Responses send `Connection: close`.
5. **Flash wear.** Write to flash only on explicit save actions. The button mode is written once,
   2 s after the last press. Never write NVS or files every loop.
6. **File-format compatibility.** The `key` strings in `effect_meta.h` (types and params) are the
   public JSON format. Users' saved files and AI-written shows depend on them. Don't rename or
   remove them; add new things instead. Append new params **at the end** of a type (saved slider
   limits are stored by position). Max 6 params per type (`EFFECT_PARAM_COUNT`). Keep
   `"version": 1` unless a change is truly incompatible, and then still accept version 1.
7. **UI wording** (see `.cursor/rules/ui-explanations.mdc`). Every control gets a short label plus
   a `?` with a plain-language explanation. No jargon (say "setup hotspot", not "SoftAP"; "on-time",
   not "duty"). Mobile-first: full-width sliders, no number typing except Wi‑Fi and IP fields.
   User-configurable slider ranges are saved on the controller.
8. **Keep docs in sync** in the same change: `docs/SEQUENCE_JSON.md` (tables), `docs/examples/`
   (must still pass `?check=1`), `docs/API.md`, `README.md` (button table, features).
9. **Don't commit or push** unless the user asks. Never put the user's Wi‑Fi password or other
   personal data in the repository. Wi‑Fi credentials live only on the controller.

## 11. Common changes

### Add a new effect type
1. `include/config.h`: `EFFECT_TYPE_COUNT` + 1.
2. `include/effect_meta.h`: add an enum value **at the end** and a matching `EffectMeta` entry
   **at the end** of `kMeta`. Give it a camelCase `key`, a display `name`, a one-line `blurb`,
   default duration and brightness, and params (`key`, label, unit, help text, min, max, step,
   default; `checkbox = true` for on/off; `choices` and `choiceKeys` for pick-one).
3. `src/effect.cpp` → `renderEffect()`: add a `case`. Set `outA` (yellow) and `outB` (white) to
   0–100 from `t` (ms since the entry started) and `p[0..5]`. Ask for at most 50 each when both
   colours are lit together, or 100 for a single colour. Brightness, mix, colour swap and fades are
   applied afterwards, so don't apply them yourself.
4. The factory sequence (`factorySequence()` in `src/sequence.cpp`) automatically includes every
   type once. The web page and `/api/effect-types` pick up the new type by themselves.
5. Document it in `docs/SEQUENCE_JSON.md`, bump `FIRMWARE_VERSION`, build, flash, and check (§7).

Saved slider limits reset to full ranges once after adding a type. That is expected.

### Add a parameter to an existing effect
Append it to that type's `params` in `effect_meta.h` (increase `paramCount`), use `p[n]` in
`renderEffect()`, and choose a default that reproduces the old behaviour. Older files without
the new key then look the same.

### Change button behaviour
`handleButton()` in `src/main.cpp` maps presses to actions; timings are in `include/config.h`.
Ordinary presses must not start or restart the setup hotspot. After a power-on hold that starts
the hotspot, ignore the button until it is released so a still-held button cannot turn the
lights off. Update the README button table.

### Change the web page
Edit `include/web_page.h` (HTML, CSS and JS in one raw string literal). After flashing, reload the
page. The firmware version in the page header shows which build is being served.

## 12. Releasing a version (only when the user asks)

1. Bump `FIRMWARE_VERSION`, build, flash and check (§7).
2. Copy the build: `releases/<ver>/firmware-<ver>.bin`.
3. Commit and tag: `git tag -a v<ver> -m "Firmware <ver>"`. Push only with the user's approval.

## 13. Troubleshooting

| Symptom | Likely cause / fix |
|---|---|
| `pio: command not found` | Use `python3 -m platformio …` (Windows `py -m platformio …`), or open a new terminal after `pipx ensurepath`. |
| First build very slow | It downloads the toolchain once (several hundred MB). |
| `xmas.local` doesn't resolve | Use the IP (router list or Settings tab), or the hotspot at `192.168.4.1`. |
| Upload times out or the connection resets | Send nothing else at the same time; retry. Check that the user is on the same network. |
| `HTTP 500: Update.begin failed` | Wrong file: upload `firmware.bin` from `.pio/build/beetle_esp32/`, not `.elf` or `bootloader.bin`. |
| After an update the page looks old | Hard-reload the browser and compare the `fw` shown in the page header. |
| Controller unreachable after an update | Ask the user to power-cycle it. If still unreachable, hold the button while plugging in (hotspot), or use USB flashing (§6b) with the previous release. |
| Lights the wrong colour | **Settings → Colors → Swap white ↔ yellow**. No code change needed. |
| Unexpected restarts | `GET /api/status` → `crashLog` shows what was running before each restart. |
