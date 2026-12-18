# jingle-bridge

**An over-engineered Christmas lights controller.** One ESP32 and one H-bridge drive several
two-colour (yellow / white) 36 V LED strings from the same clock, so every string shows the same
effect at the same moment, forever. You control it from your phone's browser and from a single
button on the box.

> **AI assistants:** start with [`AGENTS.md`](AGENTS.md). It covers the build toolchain on
> macOS, Linux and Windows, flashing, the HTTP API and the rules for changing the code.
> To change only the light show (no firmware build), use
> [`docs/SEQUENCE_JSON.md`](docs/SEQUENCE_JSON.md).

---

## Why it exists

Typical 25 m outdoor LED strings come with a small plug-in controller that runs its own built-in
effects. One controller has too little power for several strings, so each string gets its own.
You can switch them all on at the same moment, and at first they look synchronised. After a while
each controller's clock drifts. The effects then look random, as if every string runs on its
own, because it does.

No ready-made controller with the right voltage, enough power and a decent set of effects could be
found. So this replaces the original controllers with **one** controller. It drives all strings
in parallel from **one** output and **one** clock, so they can never drift apart.

## What it does

- Drives any number of strings in parallel (within the current limit below), always in sync.
- **Sequencer:** up to 50 entries built from 9 effect types (steady glow, fading, alternating
  flash, soft breath, random twinkle, party strobe, cascade blink, heartbeat, sparkle bursts).
  The same type can repeat with different settings. Each entry has its own duration, brightness,
  name, *Disable* and *Solo*.
- Global brightness and a global **White / Yellow mix**.
- **Phone-friendly web page:** edit the sequence live, save it to memory, download or upload it
  as a JSON file.
- **JSON sequence files plus an HTTP API**, so a person or an AI assistant can write a whole show
  as a file ([guide](docs/SEQUENCE_JSON.md), [examples](docs/examples/)).
- **Remembers everything across power cuts:** the saved show, and the mode chosen with the button.
- **Wi‑Fi:** joins your home network (`http://xmas.local/`) and has its own on-demand setup
  hotspot.
- **Over-the-air firmware updates.** No need to open the box.
- **Crash log:** records what the controller was doing before an unexpected restart.

## Hardware architecture

```
 230 V AC ──► 36 V DC power supply ──┬──────────────────────► Pololu DRV8256P  VIN
                                     │                         (H-bridge)       GND
                                     └──► DC/DC buck 36 V → 5 V ──► Beetle ESP32 VIN
                                                                    │
            Beetle ESP32  GPIO25 ─────────────────────────────► IN1 │
                          GPIO26 ─────────────────────────────► IN2 │
                          GPIO27 ─────────────────────────────► SLEEP
                          GPIO13 ◄── push button ── GND             │
                                                                    │
            DRV8256P OUT1 ──► wire 1 of every LED string (in parallel)
            DRV8256P OUT2 ──► wire 2 of every LED string (in parallel)
```

| Part | Used here | Notes |
|---|---|---|
| Microcontroller | **DFRobot Beetle ESP32 (DFR0575)** | Classic ESP32, 16 MB flash, CH340 USB serial, powered with 5 V on VIN. |
| H-bridge | **Pololu DRV8256P Single Brushed DC Motor Driver Carrier** (TI DRV8256P) | IN/IN control, 4.5–48 V, about **1.9 A continuous**, overcurrent and thermal protection. |
| Main power supply | 36 V DC, constant voltage | **You choose it.** Size it with the rule [below](#how-many-strings). |
| Buck converter | 36 V → 5 V DC | Powers the ESP32. Any small module rated for the input voltage will do. |
| Button | Normally open, momentary | Between GPIO13 and GND. No resistor needed (internal pull-up). |
| LED strings | 36 V, two-wire, two colour groups in opposite polarity | Original controllers disconnected. |

### Wiring

| From | To |
|---|---|
| Power supply **+36 V** | Pololu **VIN** and buck converter **IN+** |
| Power supply **−** | Pololu **GND**, buck converter **IN−** and Beetle **GND** (all grounds common) |
| Buck converter **OUT+ (5 V)** | Beetle **VIN** |
| Buck converter **OUT−** | Common GND |
| Beetle **D2 / GPIO25** | Pololu **IN1** |
| Beetle **D3 / GPIO26** | Pololu **IN2** |
| Beetle **D4 / GPIO27** | Pololu **SLEEP** |
| Beetle **D7 / GPIO13** | Button, other side of button to GND |
| Pololu **OUT1** | Wire 1 of **every** LED string |
| Pololu **OUT2** | Wire 2 of **every** LED string |
| Pololu **VM** | Not connected |
| Pololu **FAULT** | Optional: Beetle A0 / GPIO36 with a 10 kΩ pull-up to 3V3 (not used by the firmware yet) |

Neither LED wire goes to ground directly. Only the H-bridge outputs drive them.
More detail (truth table, timing, start-up order, current measurement, other boards) is in
[`docs/HARDWARE.md`](docs/HARDWARE.md).

### How two colours run on two wires

Each string has two groups of LEDs connected in opposite directions. Current one way lights
**yellow**, and current the other way lights **white**. The H-bridge flips the polarity 200 times per
second. Within each 5 ms slice it spends some time "yellow", some time "white" and the rest off.
Changing those shares sets each colour's brightness, so both colours appear lit at once. All
strings share the same two output wires, which is why they stay synchronised.

### How many strings

All strings hang in parallel on one H-bridge, so their currents add up. Only one colour group is
lit at any instant, so the load is the current of **one** colour group per string while it is fully on.

- **Measured on the reference strings:** one 25 m string draws about **120 mA, up to 150 mA**,
  when fully on. **Measure your own.** Other strings can differ a lot
  ([how to measure](docs/HARDWARE.md#measuring-the-current-of-one-string)).
- **Driver limit:** the Pololu DRV8256P carrier is rated about **1.9 A continuous**. Leave about
  25 % margin for heat and switch-on surges, which gives about **1.4 A** for strings.

| Current per string | Theoretical max (1.9 A) | **Recommended (≈1.4 A)** |
|---|---|---|
| 120 mA | 15 strings | **11 strings** |
| 150 mA | 12 strings | **9 strings** |

So plan on **up to about 9 strings of 25 m** with strings like the reference ones. That's
**11** if yours really draw only 120 mA. The reference build drives four. Long feeder cables, warm
enclosures or different strings lower this. The *Hardware brightness limit* (Settings) reduces
average power but not the current while the LEDs are lit.

**Power supply: your choice.** The final number of strings also depends on the supply you
install. It must deliver at least:

```
supply watts ≥ 36 V × (number of strings × current per string) × 1.25  +  about 3 W for the electronics
```

For example, 9 strings × 0.15 A = 1.35 A needs at least 36 × 1.35 × 1.25 + 3 ≈ **64 W**. A
bigger supply is fine; the strings only draw what they need. A smaller one limits the number of
strings below the driver limit. Use a constant-voltage 36 V supply rated for outdoor or
enclosure use as appropriate.

## Using it

### The button

| Press | What happens |
|---|---|
| **Short press** | Play only the **next enabled effect** in the sequence, on repeat (solo). Disabled effects are skipped. After the last one, it goes back to playing the **whole sequence**. If the lights are off, a short press turns them back on. |
| **Double press** | Play the **whole sequence** again. |
| **Long press (2 s)** | Lights **completely off**. Any press turns them back on. |
| **Every press** | Also turns on the setup hotspot, or keeps it on for another 10 minutes. |
| **Hold while plugging in** | Hotspot on from the start. The lights blink 3 times to confirm. |

The mode chosen with the button is remembered by itself after about 2 seconds, and comes back
after a power cut. "Off" is not remembered: after a power cut the lights always come back on.

### The web page

- **On your home Wi‑Fi** (after setting it up once): open `http://xmas.local/` or the
  controller's IP address.
- **Without home Wi‑Fi:** press the button once, join the Wi‑Fi network **`xmas.net`** (password
  in `include/config.h`, default `siw-zeek-falk`), then open `http://192.168.4.1/`. The hotspot
  switches itself off after 10 minutes with nobody connected, or after 15 minutes without anyone
  using the page.

The **Sequence** tab edits the show live. Changes play immediately but are only kept after
**Save to memory**. The **Settings** tab has the sequence file download and upload, home Wi‑Fi,
colour swap, hardware brightness limit, slider ranges, crash log and firmware update. Every control
has a `?` that explains it.

### Changing the light show (no programming)

Download the sequence file from **Settings → Sequence file**. Edit it by hand, or ask an AI
assistant using [`docs/SEQUENCE_JSON.md`](docs/SEQUENCE_JSON.md). Then upload it again. The
controller checks the file and lists any mistakes before loading it. Ready-made shows are in
[`docs/examples/`](docs/examples/).

### Updating or changing the firmware

- **Ready-made firmware:** [`releases/`](releases/) has a `firmware-<version>.bin` for each
  version. Upload it in **Settings → Update software**. Your show and Wi‑Fi settings are kept.
- **Changing the code:** follow [`AGENTS.md`](AGENTS.md). It works the same on macOS, Linux and
  Windows. You can point your AI assistant at this repository and ask it to make the change, build
  it and upload it over Wi‑Fi.

## Other boards

The firmware is written for the **DFRobot Beetle ESP32** with the **Arduino-ESP32** framework
(PlatformIO, core 4.x). Nothing in it is specific to that board apart from the pin numbers and the
flash size. It can easily be moved to any other ESP32 board, and with some work to other ESP32
chips. See [`docs/HARDWARE.md`](docs/HARDWARE.md#using-a-different-board).

## Safety and security

- 36 V DC is not dangerous to touch, but the mains side of the power supply is. Keep the mains
  wiring enclosed and use a suitable outdoor-rated enclosure.
- Change the hotspot password in `include/config.h` before you build your own firmware. The
  default one is public in this repository.
- Anyone on your home network can open the controller's page and upload firmware. There is no
  login. Don't put it on a network you don't trust.

## Repository layout

| Path | Contents |
|---|---|
| `src/`, `include/` | Firmware source (C++, Arduino framework). |
| `platformio.ini` | Build configuration (pinned versions). |
| `tools/ota_upload.py` | Upload firmware over Wi‑Fi (Python 3, no extra packages). |
| `releases/` | Ready-built firmware for each version. |
| `docs/SEQUENCE_JSON.md` | Light-show file format (for people and AI assistants). |
| `docs/examples/` | Example light shows. |
| `docs/API.md` | HTTP API reference. |
| `docs/HARDWARE.md` | Wiring details, current measurement, other boards. |
| `AGENTS.md` | Complete guide for AI coding assistants. |

## License

[Creative Commons Attribution-NonCommercial-ShareAlike 4.0](LICENSE) (CC BY-NC-SA 4.0).

- **You may** use, copy, modify and share this project.
- **Attribution:** credit this project and link to
  [github.com/RoCkaZ/jingle-bridge](https://github.com/RoCkaZ/jingle-bridge).
- **NonCommercial:** no commercial use. Don't sell it, or products or services based on it.
- **ShareAlike:** if you share a modified version, share it under this same license, including
  your source code and documentation.

No warranty: you build and run this at your own risk.
