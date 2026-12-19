# HTTP API reference

The controller serves its web page and a small JSON API on port 80. The base URL is one of:

- `http://xmas.local/` when on the same home network, if your system supports `.local` names;
- `http://<controller-ip>/`, where the IP is shown in your router's device list, on the serial
  console at start-up, and on the Settings tab;
- `http://192.168.4.1/` when connected to the controller's own hotspot `xmas.net`.

General rules:

- **One request at a time.** The controller's web server handles requests one by one. Don't
  fire parallel requests; wait for each reply.
- Request bodies are JSON with `Content-Type: application/json`. Replies are JSON unless noted.
  Errors are plain text with HTTP status 400, 404, 422 or 500.
- There is **no login**. Anyone on the network can call the API.
- **Live versus saved:** changes to the show take effect immediately, but stay only in memory until
  `POST /api/save` or `POST /api/sequence?save=1`. The reply field `dirty: true` means there are
  unsaved changes. Settings marked *saved immediately* below are written to memory right away.
- Entry numbers: `soloIndex` and `playingIndex` are **0-based**, and `-1` means "none / whole
  sequence". In sequence **files**, `solo` is **1-based** (see
  [SEQUENCE_JSON.md](SEQUENCE_JSON.md)). Live edits address entries by `uid`, a number that the
  `?ui=1` sequence view gives each entry. It changes after a restart or an upload.

## Reading

### `GET /api/status`
Everything about the current state. Example (abridged):

```json
{
  "fw": "2.0.0", "uptimeSec": 630, "freeHeap": 186344, "minFreeHeap": 175852,
  "maxLoopGapMs": 11, "resetReason": "software",
  "apEnabled": true, "apSsid": "xmas.net", "apIp": "192.168.4.1", "apClients": 0,
  "staEnabled": true, "staSsid": "HomeWifi", "useDhcp": true,
  "ip": "", "gateway": "", "subnet": "", "dns": "",
  "staStatus": "connected", "staIp": "192.168.1.50", "staRssi": -70, "mdns": "http://xmas.local/",
  "on": true, "playingIndex": 4, "playingUid": 10, "currentName": "Random twinkle", "fading": false,
  "soloIndex": -1, "dirty": false, "rev": 3, "entryCount": 9,
  "globalBrightness": 100, "whitePercent": 50, "maxDutyPercent": 90, "swapColors": false,
  "brightnessGamma": 2.2,
  "crashLog": []
}
```

- `fw` is the firmware version. Check it after every update.
- `rev` increases whenever the list of entries changes structurally. Reload the sequence when it
  changes.
- `crashLog` lists unexpected restarts, newest first. Each has `reason`, `fw`, `hw` (chip reset
  codes) and, when available, `snapshot: true` with `stage`, `lastAction`, `lastActionAgoMs`,
  `entryNo`, `effect`, `lightsOn`, `wifiStatus`, `hotspotOn`, `freeHeap`, `maxLoopGapMs`,
  `uptimeSec` and `epoch` (Unix time, 0 if the clock was unknown).

### `GET /api/sequence`
The current show (including unsaved changes) in the exchange file format.

| Query | Effect |
|---|---|
| `?pretty=1` | Indented output. |
| `?download=1` | Sent as a file attachment `xmas-sequence.json`. |
| `?ui=1` | Adds `uid` per entry and top-level `dirty`, `rev` and `max` (used by the web page). |

### `GET /api/effect-types`
The machine-readable effect catalogue: `format`, `version`, `maxEntries`, `maxNameLength`,
`durationSec{min,max}` and `types[]`. Each type has `type` (the key used in files), `name`,
`blurb`, `defaults{durationSec,brightness}` and `params[]`. Each param has `key`, `label`, `unit`,
`help`, `kind` (`number`, `toggle` or `choice`), `min`, `max`, `step` and `default`. Choice params
also have `choices` (file keys) and `choiceLabels`.

### `GET /api/limits`
The slider ranges shown on the web page: `globalBrightness{min,max}`, `whitePercent{min,max}`, and
`types{<type>:{durationSec{min,max},brightness{min,max},params{<key>:{min,max}}}}`.

## Whole-sequence upload

### `POST /api/sequence`
Body: a sequence file ([format](SEQUENCE_JSON.md)). Max 32 KB.

| Query | Effect |
|---|---|
| `?check=1` | Validate only. Nothing changes. |
| *(none)* | Validate, then load and play it now (not saved). |
| `?save=1` | Validate, load, play and save. Adds `"saved": true` or `"saveError": "..."` to the reply. |

Reply (HTTP 200 if `ok`, otherwise 422):
`{"ok", "applied", "entries", "errorCount", "errors": [...], "warnings": [...]}`.

## Live editing

| Request | Body | Effect |
|---|---|---|
| `POST /api/entry` | `{"uid": 12, "name"?, "disabled"?, "durationSec"?, "brightness"?, "params"?: {"key": value}}` | Change fields of one entry. Unknown param keys are ignored and values are clamped. Reply `{"ok", "dirty", "soloIndex"}`. |
| `POST /api/seq-op` | `{"op": "add", "type": "fading", "uid"?: afterUid}` | Insert a new entry with defaults after `uid`, or at the end. |
| | `{"op": "remove", "uid": 12}` | Delete an entry. |
| | `{"op": "move", "uid": 12, "to": 0}` | Move to 0-based position `to`. |
| | `{"op": "duplicate", "uid": 12}` | Copy below itself. |
| | `{"op": "type", "uid": 12, "type": "heartbeat"}` | Change type. Name, disabled, duration and brightness are kept; params reset to defaults. |
| | `{"op": "factory"}` | Replace the show with the factory sequence. |
| | | `seq-op` replies `{"focus": uid, "seq": <ui sequence>}`. HTTP 400 with text on failure (e.g. list full). |
| `POST /api/solo` | `{"uid": 12}` or `{"uid": -1}` | Solo one entry, or play the whole sequence. Turns the lights on if off. |
| `POST /api/next` | none | Same as a short button press (next solo, then whole sequence). Also `/api/skip`. Returns status. |
| `POST /api/whole` | none | Same as a double press. Returns status. |
| `POST /api/power` | `{"on": true}` or `{"on": false}` (omit to toggle) | Lights on or off (not remembered). Returns status. |
| `POST /api/brightness` | `{"globalBrightness": 0–100}` | Overall brightness. |
| `POST /api/mix` | `{"whitePercent": 0–100}` | White / Yellow mix. |
| `POST /api/save` | none | Save the show and solo choice to memory. |

## Settings (saved immediately)

| Request | Body | Effect |
|---|---|---|
| `POST /api/limits` | same shape as `GET /api/limits` (any subset), or `{"reset": true}` | Slider ranges for the web page. Returns the new limits. |
| `POST /api/colors` | `{"swapColors": true}` | Swap the yellow and white outputs. |
| `POST /api/max-duty` | `{"maxDutyPercent": 5–100}` | Hardware brightness limit (share of each PWM period that may be lit). Raising it increases average power. |
| `POST /api/gamma` | `{"brightnessGamma": 1.0–3.0}` | Brightness curve. `1.0` is a straight scale. `2.2` is the default. Higher values make the low end change more gently. |
| `POST /api/wifi` | `{"staEnabled", "ssid", "password"?, "useDhcp", "ip", "gateway", "subnet", "dns"}` | Home Wi‑Fi. An empty or missing password keeps the saved one. The controller checks that the values were stored, then reconnects, so its IP may change. It keeps retrying until the network joins. |
| `POST /api/ap` | `{"on": true}` or `{"on": false}` | Setup hotspot on or off now. |
| `POST /api/crash-log/clear` | none | Clear the crash log. |

## Firmware update

### `POST /api/ota`
`multipart/form-data` with one file field named `firmware` containing `firmware.bin`. Reply
`200 OK — rebooting` (plain text), then the controller restarts with the new firmware in about 10 s.
On failure, HTTP 500 with a reason, and the old firmware keeps running. Use
`tools/ota_upload.py`, `curl -F "firmware=@firmware.bin" http://<ip>/api/ota`, or the web page.
