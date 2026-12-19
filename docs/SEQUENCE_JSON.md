# Christmas lights: sequence file (JSON) guide

This document describes the file that holds the light show of the Christmas-lights controller.
It is written so that a person **or an AI assistant** can read it, then create or edit a sequence
file correctly.

> **Instructions for an AI assistant.** When asked to make or change a light show:
> 1. Produce one JSON object in the format below (start from `docs/examples/` if helpful).
> 2. Use only the type names and setting names listed in [Effect types](#effect-types). Spelling
>    matters (case does not).
> 3. Keep every number inside the listed range. Toggles are `true`/`false`; choices are the
>    quoted words listed.
> 4. Leave out any setting you do not want to change; the default for that type is used.
> 5. Ask the controller to check the file before loading it (see [Talking to the controller](#talking-to-the-controller)).

---

## What a sequence is

The controller drives one string of lights with two colors, **yellow** and **white**.
A *sequence* is an ordered list of up to **50 entries**. Each entry is one effect (for example
"Fading" or "Heartbeat") with its own settings, a duration and a brightness.

- With no **solo**, the controller plays every enabled entry in order, each for its duration,
  with a short fade between them, then starts again from the top.
- With **solo** set, only that one entry plays, forever.
- The same effect type can appear many times with different settings (e.g. a slow fade and a
  fast fade).
- A **disabled** entry stays in the list but is skipped.

## Complete example

```json
{
  "format": "xmas-sequence",
  "version": 1,
  "globalBrightness": 100,
  "whitePercent": 50,
  "solo": null,
  "entries": [
    {
      "type": "fading",
      "name": "Slow warm fade",
      "disabled": false,
      "durationSec": 30,
      "brightness": 100,
      "params": { "cycleTime": 6, "overlap": 50, "minGlow": 0, "fadeOutBetweenCycles": false }
    },
    {
      "type": "heartbeat",
      "durationSec": 15,
      "params": { "restAfterBeat": 900, "fadeOutLastThump": true }
    },
    { "type": "steadyGlow", "durationSec": 20, "brightness": 60 }
  ]
}
```

## Top-level fields

| Field | Required | Value | Meaning |
|---|---|---|---|
| `format` | recommended | `"xmas-sequence"` | Marks the file type. Any other value is an error. |
| `version` | recommended | `1` | Format version. Higher versions are rejected. |
| `globalBrightness` | no (default 100) | 0–100 | Master brightness in percent; multiplies every entry's brightness. |
| `whitePercent` | no (default 50) | 0–100 | Global White / Yellow mix. 50 = both colors as the effects intend. Lower favors yellow, higher favors white; 0 = yellow only, 100 = white only. Applies to every effect. |
| `solo` | no (default `null`) | `null` or an entry number | `null` plays the whole sequence. A number plays only that entry. **Numbers start at 1** (first entry = 1). A soloed entry plays even if it is disabled. |
| `entries` | **yes** | list | The entries, in play order. 0 to 50 items. An empty list leaves the lights dark. |

## Entry fields

| Field | Required | Value | Meaning |
|---|---|---|---|
| `type` | **yes** | type name | Which effect. See [Effect types](#effect-types). The display name (e.g. `"Cascade blink"`) also works. |
| `name` | no (default `""`) | text, up to 24 characters | Your label, shown in the web page. Longer names are shortened. |
| `disabled` | no (default `false`) | `true` / `false` | `true` keeps the entry but skips it. |
| `durationSec` | no (type default) | 1–600 | How long the entry plays, in seconds, before the next one. Ignored while the entry is soloed or is the only enabled entry (it then plays continuously). |
| `brightness` | no (type default) | 0–100 | Brightness of this entry, in percent of `globalBrightness`. |
| `params` | no | object | The effect's own settings, `{ "settingName": value, ... }`. Any setting left out uses that type's default. |

Rules for values:

- Numbers may have decimals where the step below is less than 1 (e.g. `cycleTime: 1.5`).
- Toggle settings take `true` or `false` (`1`/`0` are also accepted).
- Choice settings take one of the listed words in quotes (e.g. `"fadeDown"`).
- `uid`, `dirty`, `rev` and `max` appear in the controller's own web-page data. They are ignored on
  upload and can be left in or removed.

## Effect types

Times marked **ms** are milliseconds (1000 ms = 1 second).

### `steadyGlow`: Steady glow
White and yellow stay lit together. The global White / Yellow mix sets how much of each.
Default duration 20 s, brightness 62. **No settings.**

### `fading`: Fading
Yellow fades up and down, then white. Overlap controls the gap or blend between them.
Default duration 25 s, brightness 100.

| Setting | Range | Step | Default | Unit | Meaning |
|---|---|---|---|---|---|
| `cycleTime` | 0.5–30 | 0.1 | 1.5 | seconds | Time for one color to fade fully in and fully out. |
| `overlap` | −100–100 | 1 | 40 | % | −100: a full cycle of darkness between colors. 0: next color starts as the first finishes. +50: next color starts rising as the first peaks. +100: both fade together. |
| `minGlow` | 0–90 | 1 | 0 | % | Lowest level either color reaches (a floor instead of full black). |
| `fadeOutBetweenCycles` | toggle | | `true` | | `true`: everything fades out after white before yellow starts again. `false`: yellow starts while white is still fading (only matters when overlap > 0). Tip: `false` with overlap 50 gives a smooth steady swap. |

### `alternatingFlash`: Alternating flash
Hard on/off flashes: yellow, pause, white, pause. Default duration 15 s, brightness 100.

| Setting | Range | Step | Default | Unit | Meaning |
|---|---|---|---|---|---|
| `onTime` | 50–2000 | 10 | 400 | ms | How long each flash stays lit. |
| `offTime` | 50–2000 | 10 | 50 | ms | Dark time between flashes. |

### `softBreath`: Soft breath
Both colors brighten and dim together like breathing. Default duration 20 s, brightness 100.

| Setting | Range | Step | Default | Unit | Meaning |
|---|---|---|---|---|---|
| `period` | 1–20 | 0.1 | 5 | seconds | One full dim → bright → dim cycle. |
| `minLevel` | 0–100 | 1 | 10 | % | Dimmest point. Keep it ≤ `maxLevel`. |
| `maxLevel` | 0–100 | 1 | 100 | % | Brightest point. Keep it ≥ `minLevel`. |

### `randomTwinkle`: Random twinkle
Sparse random sparks on yellow or white. Default duration 18 s, brightness 100.

| Setting | Range | Step | Default | Unit | Meaning |
|---|---|---|---|---|---|
| `averageGap` | 40–1000 | 10 | 180 | ms | Typical wait between spark attempts. |
| `sparkLength` | 10–500 | 5 | 60 | ms | How long a spark stays fully lit. |
| `sparkChance` | 5–100 | 1 | 55 | % | Odds that a gap produces a spark. |
| `fadeDown` | toggle | | `true` | | `true`: a spark dims away gradually. `false`: it switches off instantly. |
| `fadeDownLength` | 20–2000 | 10 | 200 | ms | How long a spark takes to dim away (only when `fadeDown` is `true`). |

### `partyStrobe`: Party strobe
Police-style batches: a batch of blinks on yellow, a gap, then a batch on white, or both together.
Default duration 10 s, brightness 100.

| Setting | Range | Step | Default | Unit | Meaning |
|---|---|---|---|---|---|
| `blinksPerBatch` | 1–12 | 1 | 10 | count | Blinks in one batch. |
| `blinkRate` | 1–20 | 0.1 | 20 | blinks per second | Spacing of blinks inside a batch. |
| `gapBetweenBatches` | 0–2000 | 10 | 0 | ms | Dark pause after each batch. |
| `bothColorsTogether` | toggle | | `false` | | `true`: both colors blink together. `false`: batches alternate yellow, white. |
| `blinkLength` | 10–1000 | 5 | 60 | ms | How long each blink is lit. Capped about 10 ms below the time between blinks (1000 / `blinkRate` ms), so blinks stay separate. |

### `cascadeBlink`: Cascade blink
Yellow, then white, then a pause, like a two-step chase. Default duration 16 s, brightness 100.

| Setting | Range | Step | Default | Unit | Meaning |
|---|---|---|---|---|---|
| `stepTime` | 50–1500 | 10 | 250 | ms | How long each color's step lasts, including any fade. |
| `pause` | 50–3000 | 10 | 500 | ms | Dark gap after both colors have had their step. |
| `fade` | choice | | `"none"` | | `"none"`: steps switch instantly. `"fadeUp"`: each step starts dark and rises to full over `fadeLength`. `"fadeDown"`: each step is full, then dims away over its last `fadeLength` instead of switching off. |
| `fadeLength` | 10–1500 | 10 | 100 | ms | Length of the fade; happens inside `stepTime`, so it is capped at `stepTime`. |

### `heartbeat`: Heartbeat
Double-thump pulse on both colors with a rest between beats. Default duration 18 s, brightness 100.

| Setting | Range | Step | Default | Unit | Meaning |
|---|---|---|---|---|---|
| `thumpLength` | 40–400 | 5 | 120 | ms | How long each thump stays lit. |
| `gapBetweenThumps` | 40–400 | 5 | 100 | ms | Space between the two thumps. |
| `restAfterBeat` | 100–3000 | 10 | 700 | ms | Quiet time before the next double thump. |
| `fadeOutLastThump` | toggle | | `false` | | `true`: the second thump dims away instead of switching off. |
| `fadeOutLength` | 20–3000 | 10 | 300 | ms | How long the second thump takes to dim; capped at `restAfterBeat`. |

### `sparkleBursts`: Sparkle bursts
Dim base light with bright bursts on a timer. Default duration 20 s, brightness 100.

| Setting | Range | Step | Default | Unit | Meaning |
|---|---|---|---|---|---|
| `baseLevel` | 0–100 | 1 | 25 | % | Background glow between bursts. |
| `burstLength` | 40–1000 | 10 | 150 | ms | How long each bright burst lasts. |
| `timeBetweenBursts` | 200–5000 | 20 | 1200 | ms | Spacing from one burst start to the next. |

The controller can also report this list itself: `GET /api/effect-types` (see below). If this
document and the controller ever disagree, the controller is right.

## Checking: errors and warnings

Before loading, the controller checks the whole file and returns a report:

```json
{
  "ok": false, "applied": false, "entries": 4, "errorCount": 1,
  "errors":   ["Entry 2: unknown type \"sparkles\". Valid types: steadyGlow, fading, ..."],
  "warnings": ["Entry 1 (fading): cycleTime 99 is outside 0.5–30; using 30."]
}
```

- **Errors** stop the load. Nothing changes on the lights. Errors are: invalid JSON, wrong
  `format`, a `version` higher than 1, missing `entries`, more than 50 entries, a missing or unknown
  `type`, an unknown setting name for that type, a value of the wrong kind (text where a number is
  needed, an unknown choice word, etc.), or an invalid `solo` number. File size limit: 32 KB.
- **Warnings** do not stop the load. They cover a number outside its range (it is moved to the
  nearest allowed value), an unknown extra field (ignored), and a name longer than 24
  characters (shortened).
- At most 40 lines of each kind are listed; `errorCount` gives the true total.

## Talking to the controller

The controller's web address is `http://xmas.local` or its IP on your network (for example
`http://192.168.1.50`; check your router or the web page's Settings tab). It is
`http://192.168.4.1` when your phone or computer is connected to its own setup hotspot. In the
examples below, replace `192.168.1.50` with your controller's address. They work the same on
macOS, Linux and Windows; `curl` is built into all three (on Windows 10+ as `curl.exe`).

| Request | What it does |
|---|---|
| `GET /api/sequence` | Returns the sequence that is playing now (including unsaved changes) in this format. Add `?pretty=1` for indented output. |
| `POST /api/sequence?check=1` | Checks the file you send. Nothing is loaded. |
| `POST /api/sequence` | Checks, then loads and plays the file immediately. **Not saved**: a restart or power cut brings back the previously saved show. |
| `POST /api/sequence?save=1` | Checks, loads, plays **and saves** it so it survives restarts. The reply also contains `"saved": true` or a `"saveError"`. |
| `GET /api/effect-types` | The effect types and their settings, ranges and defaults, as JSON. |

Send the file as the request body with `Content-Type: application/json`. A failed check returns
HTTP status 422 with the report; success returns 200.

The web page offers the same thing without any commands: **Settings → Sequence file** has
*Download*, and *Upload* with the check report, then a choice of *Try it (not saved)* or
*Load and save*.

### PowerShell (Windows)

```powershell
$ip = "192.168.1.50"
# Download the current show
Invoke-RestMethod "http://$ip/api/sequence?pretty=1" | ConvertTo-Json -Depth 10 | Set-Content show.json
# Check a file
Invoke-RestMethod -Method Post -ContentType "application/json" -InFile show.json "http://$ip/api/sequence?check=1"
# Load and save it
Invoke-RestMethod -Method Post -ContentType "application/json" -InFile show.json "http://$ip/api/sequence?save=1"
```

A failed check makes `Invoke-RestMethod` throw. The report is in the error message.

### curl (macOS, Linux, Windows)

```sh
curl -s "http://192.168.1.50/api/sequence?pretty=1" -o show.json
curl -s -X POST -H "Content-Type: application/json" --data-binary @show.json "http://192.168.1.50/api/sequence?check=1"
curl -s -X POST -H "Content-Type: application/json" --data-binary @show.json "http://192.168.1.50/api/sequence?save=1"
```

### Python

```python
import json, urllib.request, urllib.error

def send(ip, path, data):
    req = urllib.request.Request(f"http://{ip}{path}", data=json.dumps(data).encode(),
                                 headers={"Content-Type": "application/json"}, method="POST")
    try:
        return json.loads(urllib.request.urlopen(req, timeout=10).read())
    except urllib.error.HTTPError as e:
        return json.loads(e.read())

show = json.load(open("show.json", encoding="utf-8"))
report = send("192.168.1.50", "/api/sequence?check=1", show)
print(report)
if report["ok"]:
    print(send("192.168.1.50", "/api/sequence?save=1", show))
```

Send one request at a time; the controller handles requests one by one.

## What the file does not contain

The sequence file holds only the show. These stay on the controller and are never changed by
uploading a file:

- Wi‑Fi network, password and IP settings, and the setup hotspot.
- The hardware brightness limit, the brightness curve, and the "swap colors" setting.
- The slider ranges chosen under **Settings → Slider limits**. They only limit the web-page
  sliders. Uploaded values are checked against the full ranges in this document.

## How it relates to the button and the web page

- The **box button**: a short press solos the next enabled entry, and after the last one goes back to
  the whole sequence. A double press plays the whole sequence. A long press turns the lights off,
  and any press turns them back on. The solo chosen with the button is remembered automatically
  after about 2 seconds.
- In the web page, edits play immediately but are only kept after **Save to memory**.
- `GET /api/sequence` shows `solo` as an entry number (1-based), exactly as you would upload it.

## Examples

See [`docs/examples/`](examples/):

| File | What it shows |
|---|---|
| [`starter-show.json`](examples/starter-show.json) | A starting sample: a full 30-entry, ~4.5-minute Christmas show pulled from a live controller (gentle opening, lively middle, calm wind-down). |
| [`factory.json`](examples/factory.json) | The built-in factory show: every effect once, with the default settings. |
| [`calm-evening.json`](examples/calm-evening.json) | Slow, gentle effects only, slightly dimmer, warmer (more yellow). |
| [`party.json`](examples/party.json) | Fast effects, repeated types with different settings, one entry disabled. |
| [`solo-heartbeat.json`](examples/solo-heartbeat.json) | A minimal file that plays a single effect forever using `solo`. |
