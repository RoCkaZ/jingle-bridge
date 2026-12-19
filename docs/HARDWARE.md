# Hardware details

The short version (parts, wiring table, how many strings) is in the [README](../README.md#hardware-architecture).
This page holds the details needed to build, check or adapt the hardware.

## Pin assignments (DFRobot Beetle ESP32, DFR0575)

| Beetle label | ESP32 GPIO | Direction | Connects to | Firmware constant (`include/config.h`) |
|---|---|---|---|---|
| D2 | 25 | output (PWM) | Pololu IN1, **yellow** group | `PIN_IN1` |
| D3 | 26 | output (PWM) | Pololu IN2, **white** group | `PIN_IN2` |
| D4 | 27 | output | Pololu SLEEP (low = driver off) | `PIN_SLEEP` |
| D7 | 13 | input, internal pull-up | Push button to GND | `PIN_BUTTON` |
| A0 | 36 | input (optional) | Pololu FAULT + 10 kΩ pull-up to 3V3 | not used yet |

None of these are ESP32 boot-strapping pins. If yellow and white come out swapped, either swap
the two LED wires, or switch on **Settings → Colors → Swap white ↔ yellow** (no rewiring).

## H-bridge truth table (DRV8256P, IN/IN mode)

| SLEEP | IN1 | IN2 | OUT1 | OUT2 | Result |
|---|---|---|---|---|---|
| 0 | x | x | off (Hi-Z) | off (Hi-Z) | Driver asleep, lights off |
| 1 | 0 | 0 | 0 V | 0 V | Lights off |
| 1 | 1 | 0 | 36 V | 0 V | Group A (yellow) lit |
| 1 | 0 | 1 | 0 V | 36 V | Group B (white) lit |
| 1 | 1 | 1 | 36 V | 36 V | Lights off (never used) |

## How the firmware drives it

- **Time-division bipolar PWM at 200 Hz** (5 ms period), generated entirely by the ESP32's LEDC
  hardware with no interrupts. Two channels share one timer. IN1 is high from 0 to *A*, and IN2 is
  high from *A* to *A + B* (channel B's start point, `hpoint`, equals A). The rest of the period
  is off, so the two pulses can never overlap. Code: `src/bipolar_pwm.cpp`.
- **A + B ≤ 100 %** of the period, always. If an effect asks for more, both are scaled down.
- **Hardware brightness limit** (*Settings → Hardware brightness limit*, default 90 %) caps the
  lit share of every period. It is stored on the controller and survives firmware updates.
- **Brightness curve** (*Settings → Brightness curve*, default 2.2) maps the final yellow and
  white levels through `(level/100)^gamma` before PWM, so the brightness sliders feel more even.
  `1.0` restores the straight scale. It is stored with the other hardware settings.
- **Start-up order:** SLEEP low, then PWM set up with both outputs low, then SLEEP high, wait,
  then the lights start. The driver is never enabled while the outputs are undefined.
- **Lights off** (long press) puts the driver to sleep (SLEEP low).

## Measuring the current of one string

You need this number to know how many strings one controller can drive. Use a multimeter on its
DC mA or A range, in series with **one** string (break one of its two wires and put the meter in
between). Then, from the web page:

1. **Settings → Hardware brightness limit:** set **100 %** and apply. This makes the output steady
   instead of pulsed, so the meter reads the real current.
2. **Sequence tab:** press **Solo** on a **Steady glow** entry. Set its effect brightness to
   **100**, set *Overall brightness* to **100** and drag the *White / Yellow mix* fully to
   **White**. Note the reading.
3. Drag the mix fully to **Yellow** and note the reading.
4. Use the higher of the two as *current per string*.
5. Set the hardware brightness limit back to **90 %**, and don't save the show changes unless
   you want them.

Then use the rule in the [README](../README.md#how-many-strings): about 1.4 A total for the
driver (1.9 A rating with margin), and a supply sized for the total.

## Power supply

Not specified by this project; every builder picks their own. Requirements:

- Constant voltage, matching the strings (36 V for the reference strings). The DRV8256P accepts
  4.5–48 V.
- Enough current for all strings plus margin (formula in the README), plus about 3 W for the
  ESP32 and buck converter.
- A buck converter whose input range covers the supply voltage and whose output is a steady 5 V
  for the Beetle's VIN.

## Using a different board

The firmware targets the **classic ESP32** with the **Arduino-ESP32 core 4.x** (PlatformIO
platform `espressif32 @ 9.0.0`). To move it to another board:

1. **Pins:** edit `PIN_IN1`, `PIN_IN2`, `PIN_SLEEP` and `PIN_BUTTON` in `include/config.h`.
   Avoid strapping pins (GPIO 0, 2, 5, 12, 15 on classic ESP32) and input-only pins (34–39) for
   outputs.
2. **Board and flash:** in `platformio.ini`, change `board =` to your board's PlatformIO id and
   match the flash size:
   - 16 MB: keep `default_16MB.csv`.
   - 8 MB: use `default_8MB.csv`.
   - 4 MB: use `min_spiffs.csv`. The firmware is about 1.25 MB, too tight for the 4 MB default
     layout. The sequence file needs a small data partition named `spiffs`, which `min_spiffs.csv`
     has.

   Then change `board_build.flash_size` and `board_upload.flash_size` to match, or remove them.
3. **Other ESP32 chips (S2, S3, C3, C6):** the LEDC peripheral differs slightly, so check
   `src/bipolar_pwm.cpp`. It relies on two channels on one timer with a settable start point
   (`ledc_set_duty_with_hpoint`) at 16-bit resolution and 200 Hz. Reduce `kResBits` if the chip's
   timer can't do 16 bits at 200 Hz.
4. **Other H-bridges:** any IN/IN driver (IN1, IN2 and an enable or sleep line) works the same
   way. A PHASE/ENABLE driver needs `src/bipolar_pwm.cpp` rewritten.
5. **Non-ESP32 boards:** not supported as-is. Wi‑Fi, the web server, storage and over-the-air
   updates all use ESP32 libraries.

Build, then check with the steps in [`AGENTS.md`](../AGENTS.md#after-flashing-check-it-works).
Test at a low hardware brightness limit first.
