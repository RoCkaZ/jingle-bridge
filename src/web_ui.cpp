#include "web_ui.h"

#include <ArduinoJson.h>
#include <Update.h>
#include <WebServer.h>
#include <WiFi.h>
#include <esp_system.h>

#include "config.h"
#include "crash_log.h"
#include "effect.h"
#include "effect_meta.h"
#include "settings.h"
#include "wifi_ctrl.h"

namespace WebUi {

namespace {

WebServer g_server(WEB_PORT);
bool g_otaSuccess = false;
String g_otaError;
String g_metaJson;  // built once at boot from effect_meta (PROGMEM source → one heap copy)
// Solo applied from loop() — never from the TCP handler (avoids brownout/WDT under load).
volatile bool g_soloPending = false;
volatile int g_soloPendingId = -1;
char g_liveAckBuf[160];
uint32_t g_lastLoopMs = 0;
uint32_t g_maxLoopGapMs = 0;

void touchActivity() {
  WifiCtrl::noteHttpActivity();
}

void sendPlain(int code, const char* type, const String& body) {
  g_server.sendHeader("Connection", "close");
  g_server.send(code, type, body);
}

void sendPlain(int code, const char* type, const char* body) {
  g_server.sendHeader("Connection", "close");
  g_server.send(code, type, body);
}

String jsonEscape(const String& in) {
  String out;
  out.reserve(in.length() + 8);
  for (size_t i = 0; i < in.length(); ++i) {
    const char c = in[i];
    if (c == '\\' || c == '"') {
      out += '\\';
      out += c;
    } else if (c == '\n') {
      out += "\\n";
    } else if (c == '\r') {
      out += "\\r";
    } else {
      out += c;
    }
  }
  return out;
}

const char* staStatusText(int st) {
  switch (st) {
    case WL_CONNECTED:
      return "connected";
    case WL_NO_SSID_AVAIL:
      return "network not found";
    case WL_CONNECT_FAILED:
      return "failed";
    case WL_DISCONNECTED:
      return "not connected";
    default:
      return "unknown";
  }
}

const char* resetReasonText() {
  switch (esp_reset_reason()) {
    case ESP_RST_POWERON:
      return "power";
    case ESP_RST_SW:
      return "software";
    case ESP_RST_PANIC:
      return "panic";
    case ESP_RST_INT_WDT:
    case ESP_RST_TASK_WDT:
    case ESP_RST_WDT:
      return "watchdog";
    case ESP_RST_BROWNOUT:
      return "brownout";
    case ESP_RST_DEEPSLEEP:
      return "deepsleep";
    default:
      return "other";
  }
}

String statusJson() {
  const WifiSettings& w = Settings::wifiConst();
  String j;
  j.reserve(900);
  j += '{';
  j += "\"fw\":\"";
  j += FIRMWARE_VERSION;
  j += "\",\"uptimeSec\":";
  j += String(millis() / 1000UL);
  j += ",\"maxLoopGapMs\":";
  j += String(g_maxLoopGapMs);
  g_maxLoopGapMs = 0;
  j += ",\"freeHeap\":";
  j += String(ESP.getFreeHeap());
  j += ",\"minFreeHeap\":";
  j += String(ESP.getMinFreeHeap());
  j += ",\"resetReason\":\"";
  j += resetReasonText();
  j += "\",\"apEnabled\":";
  j += WifiCtrl::accessPointEnabled() ? "true" : "false";
  j += ",\"apSsid\":\"";
  j += jsonEscape(AP_SSID);
  j += "\",\"apIp\":\"";
  j += WifiCtrl::softApIp();
  j += "\",\"apClients\":";
  j += String(WifiCtrl::apClientCount());
  j += ",\"staEnabled\":";
  j += w.staEnabled ? "true" : "false";
  j += ",\"staSsid\":\"";
  j += jsonEscape(w.ssid);
  j += "\",\"useDhcp\":";
  j += w.useDhcp ? "true" : "false";
  j += ",\"ip\":\"";
  j += jsonEscape(w.ip);
  j += "\",\"gateway\":\"";
  j += jsonEscape(w.gateway);
  j += "\",\"subnet\":\"";
  j += jsonEscape(w.subnet);
  j += "\",\"dns\":\"";
  j += jsonEscape(w.dns);
  j += "\",\"staStatus\":\"";
  j += staStatusText(WifiCtrl::stationStatus());
  j += "\",\"staIp\":\"";
  j += WifiCtrl::stationIp();
  j += "\",\"staRssi\":";
  j += String(WifiCtrl::stationRssi());
  j += ",\"mdns\":\"http://";
  j += MDNS_HOSTNAME;
  j += ".local/\"";
  j += ",\"currentEffect\":";
  j += String(Effect::currentIndex());
  j += ",\"currentName\":\"";
  j += jsonEscape(Effect::currentName());
  j += "\",\"fading\":";
  j += Effect::isFading() ? "true" : "false";
  j += ",\"paused\":";
  j += Effect::isPaused() ? "true" : "false";
  j += ",\"autoCycle\":";
  j += Effect::isAutoCycle() ? "true" : "false";
  j += ",\"soloIndex\":";
  j += String(Settings::soloIndex());
  j += ",\"globalBrightness\":";
  j += String(Settings::showConst().globalBrightness);
  j += ",\"maxDutyPercent\":";
  j += String(Settings::showConst().maxDutyPercent);
  j += ",\"whitePercent\":";
  j += String(Settings::showConst().whitePercent);
  j += ",\"swapColors\":";
  j += Settings::showConst().swapColors ? "true" : "false";
  j += ",\"crashLog\":";
  j += CrashLog::toJson();
  j += '}';
  return j;
}

void appendRange(String& j, const SliderRange& r) {
  j += "{\"min\":";
  j += String(r.minV, 3);
  j += ",\"max\":";
  j += String(r.maxV, 3);
  j += '}';
}

// Values + slider limits only. Labels/help live in PROGMEM /api/meta — never rebuild
// that text on the heap (that path was OOM'ing the ESP32 during live edits).
String showJson() {
  const ShowSettings& show = Settings::showConst();
  String j;
  j.reserve(2200);
  j += "{\"globalBrightness\":";
  j += String(show.globalBrightness);
  j += ",\"maxDutyPercent\":";
  j += String(show.maxDutyPercent);
  j += ",\"whitePercent\":";
  j += String(show.whitePercent);
  j += ",\"swapColors\":";
  j += show.swapColors ? "true" : "false";
  j += ",\"globalBrightnessRange\":";
  appendRange(j, show.globalBrightnessRange);
  j += ",\"whitePercentRange\":";
  appendRange(j, show.whitePercentRange);
  j += ",\"fadeMs\":";
  j += String(EFFECT_FADE_MS);
  j += ",\"effects\":[";
  for (uint8_t i = 0; i < EFFECT_COUNT; ++i) {
    const EffectMeta& meta = effectMeta(i);
    const EffectSettings& e = show.effects[i];
    const EffectRanges& ranges = show.ranges[i];
    if (i) {
      j += ',';
    }
    j += "{\"id\":";
    j += String(i);
    j += ",\"disabled\":";
    j += e.disabled ? "true" : "false";
    j += ",\"solo\":";
    j += e.solo ? "true" : "false";
    j += ",\"audible\":";
    j += Settings::isAudible(i) ? "true" : "false";
    j += ",\"durationSec\":";
    j += String(e.durationSec);
    j += ",\"localIntensity\":";
    j += String(e.localIntensity);
    for (uint8_t p = 0; p < EFFECT_PARAM_COUNT; ++p) {
      j += ",\"p";
      j += String(p);
      j += "\":";
      j += String(effectParam(e, p), 4);
    }
    j += ",\"durationRange\":";
    appendRange(j, ranges.duration);
    j += ",\"localIntensityRange\":";
    appendRange(j, ranges.localIntensity);
    for (uint8_t p = 0; p < EFFECT_PARAM_COUNT; ++p) {
      j += ",\"p";
      j += String(p);
      j += "Range\":";
      appendRange(j, effectParamRange(ranges, p));
    }
    j += ",\"paramCount\":";
    j += String(meta.paramCount);
    j += '}';
  }
  j += "]}";
  return j;
}

const char* liveAckJson() {
  // Static buffer — no heap String churn on every Solo/slider tick.
  int n = snprintf(g_liveAckBuf, sizeof(g_liveAckBuf),
                   "{\"ok\":true,\"soloIndex\":%d,\"audible\":[", Settings::soloIndex());
  if (n < 0) {
    n = 0;
  }
  for (uint8_t i = 0; i < EFFECT_COUNT; ++i) {
    if (i) {
      n += snprintf(g_liveAckBuf + n, sizeof(g_liveAckBuf) - static_cast<size_t>(n), ",");
    }
    n += snprintf(g_liveAckBuf + n, sizeof(g_liveAckBuf) - static_cast<size_t>(n),
                  Settings::isAudible(i) ? "true" : "false");
  }
  snprintf(g_liveAckBuf + n, sizeof(g_liveAckBuf) - static_cast<size_t>(n), "]}");
  return g_liveAckBuf;
}

// Tiny JSON field readers for live patches — avoid ArduinoJson on the hot path.
bool jsonFindNumber(const String& body, const char* key, float& out) {
  const String needle = String("\"") + key + "\":";
  const int idx = body.indexOf(needle);
  if (idx < 0) {
    return false;
  }
  const char* p = body.c_str() + idx + needle.length();
  while (*p == ' ' || *p == '\t') {
    ++p;
  }
  char* end = nullptr;
  const float v = strtof(p, &end);
  if (end == p) {
    return false;
  }
  out = v;
  return true;
}

bool jsonFindBool(const String& body, const char* key, bool& out) {
  const String needle = String("\"") + key + "\":";
  const int idx = body.indexOf(needle);
  if (idx < 0) {
    return false;
  }
  const char* p = body.c_str() + idx + needle.length();
  while (*p == ' ' || *p == '\t') {
    ++p;
  }
  if (strncmp(p, "true", 4) == 0) {
    out = true;
    return true;
  }
  if (strncmp(p, "false", 5) == 0) {
    out = false;
    return true;
  }
  // Allow 1/0 from checkboxes.
  if (*p == '1') {
    out = true;
    return true;
  }
  if (*p == '0') {
    out = false;
    return true;
  }
  return false;
}

bool heapOkForShowParse() {
  return ESP.getFreeHeap() >= 28000;
}

void buildMetaJsonOnce() {
  if (g_metaJson.length()) {
    return;
  }
  g_metaJson.reserve(4500);
  g_metaJson += '[';
  for (uint8_t i = 0; i < EFFECT_COUNT; ++i) {
    const EffectMeta& m = effectMeta(i);
    if (i) {
      g_metaJson += ',';
    }
    g_metaJson += "{\"name\":\"";
    g_metaJson += jsonEscape(m.name);
    g_metaJson += "\",\"blurb\":\"";
    g_metaJson += jsonEscape(m.blurb);
    g_metaJson += "\",\"params\":[";
    for (uint8_t p = 0; p < m.paramCount; ++p) {
      if (p) {
        g_metaJson += ',';
      }
      const EffectParamMeta& pm = m.params[p];
      g_metaJson += "{\"key\":\"";
      g_metaJson += jsonEscape(pm.key);
      g_metaJson += "\",\"label\":\"";
      g_metaJson += jsonEscape(pm.label);
      g_metaJson += "\",\"unit\":\"";
      g_metaJson += jsonEscape(pm.unit);
      g_metaJson += "\",\"help\":\"";
      g_metaJson += jsonEscape(pm.help);
      g_metaJson += "\",\"step\":";
      g_metaJson += String(pm.step, 4);
      g_metaJson += ",\"checkbox\":";
      g_metaJson += pm.checkbox ? "true" : "false";
      if (pm.choices != nullptr) {
        g_metaJson += ",\"choices\":\"";
        g_metaJson += jsonEscape(pm.choices);
        g_metaJson += '"';
      }
      g_metaJson += ",\"metaMin\":";
      g_metaJson += String(pm.minV, 3);
      g_metaJson += ",\"metaMax\":";
      g_metaJson += String(pm.maxV, 3);
      g_metaJson += '}';
    }
    g_metaJson += "]}";
  }
  g_metaJson += ']';
}

void readRange(JsonObject o, SliderRange& r) {
  if (o["min"].is<float>() || o["min"].is<int>()) {
    r.minV = o["min"].as<float>();
  }
  if (o["max"].is<float>() || o["max"].is<int>()) {
    r.maxV = o["max"].as<float>();
  }
  if (r.maxV < r.minV) {
    const float t = r.minV;
    r.minV = r.maxV;
    r.maxV = t;
  }
}

bool applyShowJson(const String& body, String& err) {
  // Full show payloads with ranges can be large; reject before we OOM.
  if (body.length() > 12000) {
    err = "Payload too large";
    return false;
  }
  if (!heapOkForShowParse()) {
    err = "Low memory — try again in a moment";
    return false;
  }
  JsonDocument doc;
  const DeserializationError jerr = deserializeJson(doc, body);
  if (jerr) {
    err = "Bad JSON";
    return false;
  }

  ShowSettings& show = Settings::show();
  if (doc["globalBrightness"].is<int>() || doc["globalBrightness"].is<float>()) {
    show.globalBrightness = static_cast<uint8_t>(
        constrain(lroundf(doc["globalBrightness"].as<float>()), 0, 100));
  }
  if (doc["globalBrightnessRange"].is<JsonObject>()) {
    readRange(doc["globalBrightnessRange"].as<JsonObject>(),
              show.globalBrightnessRange);
  }
  if (doc["whitePercent"].is<int>() || doc["whitePercent"].is<float>()) {
    show.whitePercent = static_cast<uint8_t>(
        constrain(lroundf(doc["whitePercent"].as<float>()), 0, 100));
  }
  if (doc["whitePercentRange"].is<JsonObject>()) {
    readRange(doc["whitePercentRange"].as<JsonObject>(), show.whitePercentRange);
  }
  if (doc["swapColors"].is<bool>()) {
    show.swapColors = doc["swapColors"].as<bool>();
  }

  JsonArray arr = doc["effects"].as<JsonArray>();
  if (!arr.isNull()) {
    for (JsonObject o : arr) {
      if (!o["id"].is<int>()) {
        continue;
      }
      const int id = o["id"].as<int>();
      if (id < 0 || id >= EFFECT_COUNT) {
        continue;
      }
      EffectSettings& e = show.effects[id];
      EffectRanges& ranges = show.ranges[id];
      if (o["disabled"].is<bool>()) {
        e.disabled = o["disabled"].as<bool>();
      }
      if (o["durationSec"].is<int>() || o["durationSec"].is<float>()) {
        e.durationSec = static_cast<uint16_t>(constrain(
            lroundf(o["durationSec"].as<float>()),
            EFFECT_DURATION_MIN_SEC,
            EFFECT_DURATION_MAX_SEC));
      }
      if (o["localIntensity"].is<int>() || o["localIntensity"].is<float>()) {
        e.localIntensity = static_cast<uint8_t>(
            constrain(lroundf(o["localIntensity"].as<float>()), 0, 100));
      }
      if (o["durationRange"].is<JsonObject>()) {
        readRange(o["durationRange"].as<JsonObject>(), ranges.duration);
      }
      if (o["localIntensityRange"].is<JsonObject>()) {
        readRange(o["localIntensityRange"].as<JsonObject>(), ranges.localIntensity);
      }
      for (uint8_t p = 0; p < EFFECT_PARAM_COUNT; ++p) {
        char key[10];
        snprintf(key, sizeof(key), "p%u", p);
        if (o[key].is<float>() || o[key].is<int>()) {
          effectParam(e, p) = o[key].as<float>();
        }
        snprintf(key, sizeof(key), "p%uRange", p);
        if (o[key].is<JsonObject>()) {
          readRange(o[key].as<JsonObject>(), effectParamRange(ranges, p));
        }
      }
    }
  }

  int soloId = -1;
  bool anySoloField = false;
  if (!arr.isNull()) {
    for (JsonObject o : arr) {
      if (!o["id"].is<int>() || !o["solo"].is<bool>()) {
        continue;
      }
      anySoloField = true;
      const int id = o["id"].as<int>();
      if (id >= 0 && id < EFFECT_COUNT && o["solo"].as<bool>()) {
        soloId = id;
      }
    }
  }
  if (soloId >= 0) {
    Settings::setSolo(static_cast<uint8_t>(soloId));
  } else if (anySoloField) {
    Settings::clearSolo();
  }

  Effect::reloadFromSettings();
  return true;
}

void handleRoot() {
  touchActivity();
  g_server.sendHeader("Cache-Control", "no-store, no-cache, must-revalidate, max-age=0");
  g_server.sendHeader("Pragma", "no-cache");
  g_server.sendHeader("Expires", "0");
  static const char page[] PROGMEM = R"HTML(<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1,viewport-fit=cover">
<title>Christmas lights</title>
<style>
:root{--bg:#0e160e;--card:#172217;--ink:#eef3ea;--muted:#9aaf98;--line:#314632;--accent:#d4a017;--solo:#3f9a62;--dis:#6b7280;--pad:max(12px,env(safe-area-inset-left))}
*{box-sizing:border-box;-webkit-tap-highlight-color:transparent}
body{margin:0;font:16px/1.45 system-ui,-apple-system,sans-serif;background:var(--bg);color:var(--ink);padding-bottom:2rem}
header{padding:1rem var(--pad) .4rem}
header h1{margin:0;font-size:1.35rem}
header p{margin:.3rem 0 0;color:var(--muted);font-size:.92rem}
nav{display:flex;gap:.5rem;padding:.5rem var(--pad) .9rem;position:sticky;top:0;background:rgba(14,22,14,.94);backdrop-filter:blur(8px);z-index:5;border-bottom:1px solid var(--line)}
nav button{flex:1;min-height:44px;border-radius:10px;border:1px solid var(--line);background:transparent;color:var(--ink);font-weight:600;font-size:1rem}
nav button.active{background:var(--accent);border-color:var(--accent);color:#1a1405}
main{padding:.8rem var(--pad);max-width:720px;margin:0 auto}
.panel{display:none}.panel.active{display:block}
.card{background:var(--card);border:1px solid var(--line);border-radius:14px;padding:1rem;margin-bottom:.85rem}
.card.dimmed{opacity:.55}
.card h2,.card h3{margin:0 0 .35rem;font-size:1.1rem}
.blurb,.hint{color:var(--muted);font-size:.9rem;margin:.25rem 0 .7rem}
.now{font-size:1.2rem;font-weight:600;margin:.2rem 0 .6rem}
label.row{display:flex;align-items:center;justify-content:space-between;gap:.5rem;margin:.85rem 0 .35rem;color:var(--muted);font-size:.9rem}
label.row button.help{width:32px;height:32px;border-radius:50%;border:1px solid var(--line);background:#0c140e;color:var(--accent);font-weight:700}
.helpbox{display:none;margin:.25rem 0 .5rem;padding:.65rem;border-radius:8px;background:#0c140e;border:1px solid var(--line);color:var(--muted);font-size:.88rem}
.helpbox.open{display:block}
input[type=range]{width:100%;height:36px;margin:0}
.val{color:var(--ink);font-variant-numeric:tabular-nums;font-weight:600}
.btn-row{display:flex;gap:.45rem;flex-wrap:wrap;margin:.4rem 0}
button.tog,button.primary,button.secondary,button.danger{min-height:44px;border:0;border-radius:10px;padding:.65rem 1rem;font-weight:600;font-size:1rem}
button.tog{background:#243328;color:var(--ink);border:1px solid var(--line);flex:1}
button.tog.on-solo{background:var(--solo);color:#04140a;border-color:var(--solo)}
button.tog.on-dis{background:var(--dis);color:#fff}
button.primary{background:var(--accent);color:#1a1405}
button.secondary{background:#2a3f31;color:var(--ink)}
button.danger{background:#c45c4a;color:#fff}
.checks{display:flex;flex-wrap:wrap;gap:.8rem;align-items:center;margin:.6rem 0}
.checks label{color:var(--ink);display:flex;gap:.4rem;align-items:center;min-height:44px}
input[type=text],input[type=password],input[type=number],input[type=file]{width:100%;min-height:44px;padding:.65rem;border-radius:10px;border:1px solid var(--line);background:#0c140e;color:var(--ink);font-size:1rem}
.grid2{display:grid;grid-template-columns:1fr 1fr;gap:.6rem}
.status{margin-top:.7rem;padding:.75rem;border-radius:10px;background:#0c140e;border:1px solid var(--line);color:var(--muted);white-space:pre-wrap;font-size:.88rem}
.range-edit{display:grid;grid-template-columns:1fr 1fr;gap:.5rem;margin:.4rem 0 .8rem;padding:.6rem;border:1px dashed var(--line);border-radius:10px}
.range-edit h4{grid-column:1/-1;margin:0;font-size:.85rem;color:var(--muted);font-weight:600}
button{transition:transform .08s,filter .08s}
button:active{transform:scale(.96);filter:brightness(1.3)}
button:disabled{opacity:.6}
.choice{display:flex;gap:.4rem;margin:.2rem 0 .4rem}
.choice button{flex:1;min-height:44px;border-radius:10px;border:1px solid var(--line);background:#243328;color:var(--ink);font-weight:600;font-size:.95rem}
.choice button.on{background:var(--accent);color:#1a1405;border-color:var(--accent)}
.status.ok{color:#9be3b0;border-color:var(--solo)}
.status.err{color:#ffb4a8;border-color:#c45c4a}
.toast{position:fixed;left:50%;bottom:1.2rem;transform:translateX(-50%);padding:.75rem 1.2rem;border-radius:12px;font-weight:700;opacity:0;transition:opacity .2s;pointer-events:none;z-index:20;background:var(--solo);color:#04140a}
.toast.err{background:#c45c4a;color:#fff}
.toast.show{opacity:1}
@media(max-width:520px){.grid2{grid-template-columns:1fr}}
</style>
</head>
<body>
<header>
  <h1>Christmas lights</h1>
  <p>Touch-friendly show controls · <span id="fw-label">fw …</span></p>
</header>
<nav>
  <button id="tab-fx" class="active" type="button">Light effects</button>
  <button id="tab-set" type="button">Settings</button>
</nav>
<main>
<section id="panel-fx" class="panel active">
  <div class="card">
    <h2>Now playing</h2>
    <div class="now" id="now-playing">—</div>
    <p class="hint">Short press on the box button cycles Solo through each effect, then auto-cycle. Long press pauses (lights off) or resumes.</p>
    <div id="bright-wrap"></div>
    <div id="mix-wrap"></div>
    <div class="btn-row">
      <button class="primary" type="button" id="skip">Skip effect</button>
      <button class="secondary" type="button" id="save-show">Save to memory</button>
    </div>
    <div class="status" id="fx-status"></div>
  </div>
  <div id="effects-list"></div>
</section>
<section id="panel-set" class="panel">
  <div class="card">
    <h2>Colors</h2>
    <p class="hint">If white and yellow are swapped on the wires, turn this on. The White / Yellow mix on the Light effects tab still means the same thing.</p>
    <div class="checks"><label><input id="swap-colors" type="checkbox"> Swap white ↔ yellow outputs</label>
      <button type="button" class="help" data-help="swap-col">?</button></div>
    <div class="helpbox" id="help-swap-col">Reverses which physical LED string is treated as white vs yellow. Use this when 0% white looks wrong after wiring.</div>
    <div class="btn-row"><button class="primary" type="button" id="apply-colors">Save color settings</button></div>
    <div class="status" id="colors-status"></div>
  </div>
  <div class="card">
    <h2>Crash log</h2>
    <p class="hint">Recent unexpected restarts (watchdog, brownout, panic). Useful after the page stops responding.</p>
    <div class="status" id="crash-log">Loading…</div>
  </div>
  <div class="card">
    <h2>This controller’s own Wi‑Fi</h2>
    <p class="hint">Usually off. Hold the button while powering on (2 seconds) until the lights pulse 3 times — that turns the setup hotspot on temporarily.</p>
    <div class="status" id="ap-status">Loading…</div>
    <div class="btn-row">
      <button class="secondary" type="button" id="ap-on">Turn hotspot on now</button>
      <button class="secondary" type="button" id="ap-off">Turn hotspot off</button>
    </div>
  </div>
  <div class="card">
    <h2>Home or office Wi‑Fi</h2>
    <p class="hint">Join your normal network so you can open this page from home. After joining, try <b id="mdns-hint">http://xmas.local/</b>.</p>
    <label class="row"><span>Network name</span><button type="button" class="help" data-help="wifi-ssid">?</button></label>
    <div class="helpbox" id="help-wifi-ssid">The name of your home/office Wi‑Fi (SSID).</div>
    <input id="ssid" type="text" maxlength="32" autocomplete="off">
    <label class="row"><span>Password</span><button type="button" class="help" data-help="wifi-pass">?</button></label>
    <div class="helpbox" id="help-wifi-pass">Leave blank to keep the password already saved on the controller.</div>
    <input id="pass" type="password" maxlength="64" autocomplete="off" placeholder="leave blank to keep saved">
    <div class="checks">
      <label><input id="sta-ena" type="checkbox"> Connect to this network</label>
      <label><input id="dhcp" type="checkbox" checked> Get address automatically</label>
    </div>
    <div id="static-fields" class="grid2" style="display:none">
      <div><label class="row"><span>Fixed IP</span></label><input id="ip" type="text"></div>
      <div><label class="row"><span>Gateway</span></label><input id="gw" type="text"></div>
      <div><label class="row"><span>Subnet</span></label><input id="mask" type="text"></div>
      <div><label class="row"><span>DNS</span></label><input id="dns" type="text"></div>
    </div>
    <div class="btn-row">
      <button class="primary" type="button" id="save-wifi">Save network settings</button>
      <button class="secondary" type="button" id="refresh">Refresh</button>
    </div>
  </div>
  <div class="card">
    <h2>Hardware brightness limit</h2>
    <p class="hint">Hard ceiling on LED on-time (what you see on a scope as duty cycle). Raising this increases peak current. Changing it asks for confirmation and saves immediately.</p>
    <div id="max-duty-wrap"></div>
    <div class="btn-row">
      <button class="danger" type="button" id="apply-max-duty">Apply hardware limit</button>
    </div>
    <div class="status" id="max-duty-status"></div>
  </div>
  <div class="card">
    <h2>Slider limits</h2>
    <p class="hint">Set the lowest and highest values each effect slider can reach. Saved with Save to memory on the Light effects tab.</p>
    <div id="ranges-list"></div>
  </div>
  <div class="card">
    <h2>Update software</h2>
    <p class="hint">Upload a firmware .bin. The controller restarts after a good upload.</p>
    <input id="fw" type="file" accept=".bin">
    <div class="btn-row"><button class="danger" type="button" id="upload">Upload</button></div>
    <div class="status" id="ota-status"></div>
  </div>
</section>
</main>
<div class="toast" id="toast" role="status" aria-live="polite"></div>
<script>
const $ = id => document.getElementById(id);
let suppressLive=false, showData=null, effectMeta=[], dragQuietUntil=0;
function noteDrag(){ dragQuietUntil = Date.now() + 4000; }
// ESP32 WebServer dies if the browser opens parallel TCP connections (Solo + slider).
// One in-flight request at a time for the whole UI.
let httpChain = Promise.resolve();
function api(url, opts){
  noteDrag();
  const run = () => fetch(url, opts).then(async r => {
    const text = await r.text();
    if(!r.ok) throw new Error(text || ('HTTP '+r.status));
    const ct = r.headers.get('content-type')||'';
    if(ct.indexOf('json')>=0){ try{ return JSON.parse(text); }catch(e){ return text; } }
    return text;
  });
  const p = httpChain.then(run, run);
  httpChain = p.catch(()=>{});
  return p;
}

function showTab(name){
  const fx = name==='fx';
  $('tab-fx').classList.toggle('active', fx);
  $('tab-set').classList.toggle('active', !fx);
  $('panel-fx').classList.toggle('active', fx);
  $('panel-set').classList.toggle('active', !fx);
}
$('tab-fx').onclick = () => showTab('fx');
$('tab-set').onclick = () => showTab('set');
document.body.addEventListener('click', e => {
  const b = e.target.closest('button.help');
  if(!b) return;
  const box = $('help-'+b.dataset.help) || b.parentElement.nextElementSibling;
  if(box && box.classList.contains('helpbox')) box.classList.toggle('open');
});

function sliderField({id, label, help, min, max, step, value, unit}){
  const helpId = 'help-'+id;
  const u = unit ? ` (${unit})` : '';
  return `<label class="row"><span>${label}${u}: <span class="val" id="val-${id}">${value}</span></span>
    <button type="button" class="help" data-help="${id}">?</button></label>
    <div class="helpbox" id="${helpId}">${help||''}</div>
    <input id="${id}" type="range" min="${min}" max="${max}" step="${step}" value="${value}">`;
}

function bindSlider(el, onInput, formatVal){
  if(!el) return;
  const paint = () => {
    const v = $('val-'+el.id);
    if(v) v.textContent = formatVal ? formatVal(el.value) : el.value;
  };
  paint();
  el.addEventListener('input', () => { paint(); onInput && onInput(); });
}
function formatMix(v){
  const w = Math.round(Number(v));
  return `White ${w}% · Yellow ${100-w}%`;
}

function collectShow(includeRanges=false){
  const effects = [...document.querySelectorAll('.effect-card')].map(card => {
    const id = Number(card.dataset.id);
    const disabled = card.querySelector('.btn-dis').classList.contains('on-dis');
    const solo = card.querySelector('.btn-solo').classList.contains('on-solo');
    const out = {
      id, disabled, solo,
      durationSec: Number(card.querySelector('.dur').value),
      localIntensity: Number(card.querySelector('.loc').value),
      p0:0,p1:0,p2:0,p3:0,p4:0,p5:0
    };
    card.querySelectorAll('.param').forEach(inp => {
      out[inp.dataset.key] = inp.type==='checkbox' ? (inp.checked?1:0) : Number(inp.value);
    });
    card.querySelectorAll('.choice').forEach(c => { out[c.dataset.key] = Number(c.dataset.value); });
    return out;
  });
  const body = {
    globalBrightness: Number($('bright') ? $('bright').value : 70),
    whitePercent: Number($('mix') ? $('mix').value : 50),
    swapColors: !!($('swap-colors') && $('swap-colors').checked),
    effects
  };
  // Ranges are large — only attach when saving, not on every Solo/slider tick.
  if(includeRanges){
    document.querySelectorAll('.range-card').forEach(rc => {
      const id = Number(rc.dataset.id);
      const eff = effects.find(e => e.id===id);
      if(!eff) return;
      const grab = (prefix) => {
        const mn = rc.querySelector(`[data-r=${prefix}-min]`);
        const mx = rc.querySelector(`[data-r=${prefix}-max]`);
        if(mn && mx) return {min:Number(mn.value), max:Number(mx.value)};
        return null;
      };
      const d=grab('dur'), l=grab('loc');
      if(d) eff.durationRange=d;
      if(l) eff.localIntensityRange=l;
      PARAM_KEYS.forEach(k => { const r=grab(k); if(r) eff[k+'Range']=r; });
    });
    const gbrMin = $('gbr-min'), gbrMax = $('gbr-max');
    if(gbrMin && gbrMax) body.globalBrightnessRange = {min:Number(gbrMin.value), max:Number(gbrMax.value)};
    const wprMin = $('wpr-min'), wprMax = $('wpr-max');
    if(wprMin && wprMax) body.whitePercentRange = {min:Number(wprMin.value), max:Number(wprMax.value)};
  }
  return body;
}

async function postSolo(id){
  const data = await api('/api/solo', {
    method:'POST',
    headers:{'Content-Type':'application/json'},
    body: JSON.stringify({id})
  });
  (data.audible||[]).forEach((on, idx)=>{
    const card=document.querySelector(`.effect-card[data-id="${idx}"]`);
    if(card) card.classList.toggle('dimmed', !on);
  });
  document.querySelectorAll('.btn-solo').forEach(b=>b.classList.remove('on-solo'));
  if(data.soloIndex>=0){
    document.querySelector(`.effect-card[data-id="${data.soloIndex}"] .btn-solo`)?.classList.add('on-solo');
  }
  $('fx-status').textContent = data.soloIndex>=0 ? (`Solo effect #${data.soloIndex+1}`) : 'Auto-cycle';
}

// Tiny live patches only — never POST /api/show while dragging.
let patchTimer=null, pendingEffectPatch=null, pendingBright=null, patchInFlight=false, patchQueued=false;

async function flushPatches(){
  if(patchInFlight){ patchQueued=true; return; }
  patchInFlight=true;
  noteDrag();
  try{
    if(pendingBright!=null){
      const v=pendingBright; pendingBright=null;
      await api('/api/brightness',{method:'POST', headers:{'Content-Type':'application/json'}, body:JSON.stringify({globalBrightness:v})});
      $('fx-status').textContent='Applied (not saved yet)';
    }
    if(pendingMix!=null){
      const v=pendingMix; pendingMix=null;
      await api('/api/mix',{method:'POST', headers:{'Content-Type':'application/json'}, body:JSON.stringify({whitePercent:v})});
      $('fx-status').textContent='Applied (not saved yet)';
    }
    if(pendingEffectPatch){
      const body=pendingEffectPatch; pendingEffectPatch=null;
      const data = await api('/api/effect',{method:'POST', headers:{'Content-Type':'application/json'}, body:JSON.stringify(body)});
      if(data.audible){
        data.audible.forEach((on,id)=>{
          const card=document.querySelector(`.effect-card[data-id="${id}"]`);
          if(card) card.classList.toggle('dimmed', !on);
        });
      }
      $('fx-status').textContent='Applied (not saved yet)';
    }
  } finally {
    patchInFlight=false;
    if(patchQueued){ patchQueued=false; scheduleFlush(); }
  }
}
function scheduleFlush(){
  if(suppressLive) return;
  noteDrag();
  clearTimeout(patchTimer);
  patchTimer=setTimeout(()=>flushPatches().catch(e=>$('fx-status').textContent=String(e)), 450);
}
function patchEffect(id, fields){
  pendingEffectPatch = Object.assign(pendingEffectPatch&&pendingEffectPatch.id===id?pendingEffectPatch:{id}, fields);
  pendingEffectPatch.id = id;
  scheduleFlush();
}
function patchBright(v){
  pendingBright = v;
  scheduleFlush();
}
let pendingMix=null;
function patchMix(v){
  pendingMix = v;
  scheduleFlush();
}
const PARAM_KEYS = ['p0','p1','p2','p3','p4','p5'];
function mergeEffect(e, meta){
  return Object.assign({}, e, {
    name: meta.name,
    blurb: meta.blurb,
    params: (meta.params||[]).map(pm => {
      const r = e[pm.key+'Range'] || {};
      return {
        key: pm.key, label: pm.label, unit: pm.unit, help: pm.help,
        step: pm.step, checkbox: !!pm.checkbox,
        choices: pm.choices ? pm.choices.split('|') : null,
        min: (r.min!=null?r.min:pm.metaMin),
        max: (r.max!=null?r.max:pm.metaMax),
        metaMin: pm.metaMin, metaMax: pm.metaMax
      };
    })
  });
}

function renderEffects(data){
  suppressLive=true; showData=data;
  const br = data.globalBrightnessRange || {min:0,max:100};
  const wr = data.whitePercentRange || {min:0,max:100};
  $('bright-wrap').innerHTML = sliderField({
    id:'bright', label:'Overall brightness', unit:'%',
    help:'Master brightness for every effect. Each effect also has Effect brightness that multiplies with this (50% overall × 30% effect ≈ 15%).',
    min:br.min, max:br.max, step:1, value:data.globalBrightness
  });
  bindSlider($('bright'), () => patchBright(Number($('bright').value)));
  $('mix-wrap').innerHTML = sliderField({
    id:'mix', label:'White / Yellow mix', unit:'',
    help:'How much white vs yellow in every effect. The readout always shows both shares (they add to 100%). If the colors look backwards, use Swap white ↔ yellow in Settings.',
    min:wr.min, max:wr.max, step:1, value: data.whitePercent ?? 50
  });
  bindSlider($('mix'), () => patchMix(Number($('mix').value)), formatMix);
  if($('swap-colors')) $('swap-colors').checked = !!data.swapColors;

  const host=$('effects-list'); host.innerHTML='';
  data.effects.forEach(e => {
    const dr=e.durationRange||{min:1,max:600};
    const lr=e.localIntensityRange||{min:0,max:100};
    let params='';
    (e.params||[]).forEach(p=>{
      if(p.checkbox){
        params += `<label class="checks"><input class="param" data-key="${p.key}" type="checkbox" ${e[p.key]>=0.5?'checked':''}> ${p.label}
          <button type="button" class="help" data-help="e${e.id}${p.key}">?</button></label>
          <div class="helpbox" id="help-e${e.id}${p.key}">${p.help||''}</div>`;
      } else if(p.choices){
        const cur=Math.round(Number(e[p.key])||0);
        params += `<label class="row"><span>${p.label}</span>
          <button type="button" class="help" data-help="e${e.id}${p.key}">?</button></label>
          <div class="helpbox" id="help-e${e.id}${p.key}">${p.help||''}</div>
          <div class="choice" data-key="${p.key}" data-value="${cur}">${
            p.choices.map((c,i)=>`<button type="button" data-i="${i}" class="${i===cur?'on':''}">${c}</button>`).join('')}</div>`;
      } else {
        const id=`e${e.id}${p.key}`;
        params += sliderField({id, label:p.label, unit:p.unit, help:p.help, min:p.min, max:p.max, step:p.step, value:e[p.key]});
      }
    });
    const card=document.createElement('div');
    card.className='card effect-card'+(e.audible?'':' dimmed');
    card.dataset.id=e.id;
    card.innerHTML = `
      <div style="display:flex;justify-content:space-between;gap:.6rem;flex-wrap:wrap;align-items:flex-start">
        <div><h3>${e.id+1}. ${e.name}</h3><p class="blurb">${e.blurb}</p></div>
        <div class="btn-row" style="margin:0;min-width:160px">
          <button type="button" class="tog btn-dis ${e.disabled?'on-dis':''}">Disable</button>
          <button type="button" class="tog btn-solo ${e.solo?'on-solo':''}">Solo</button>
        </div>
      </div>
      ${sliderField({id:`e${e.id}dur`, label:'Play duration', unit:'seconds',
        help:'How long this effect runs in auto-cycle before fading to the next included effect.',
        min:dr.min, max:dr.max, step:1, value:e.durationSec})}
      ${sliderField({id:`e${e.id}loc`, label:'Effect brightness', unit:'%',
        help:'Brightness of this effect only, as a fraction of overall brightness.',
        min:lr.min, max:lr.max, step:1, value:e.localIntensity})}
      ${params}`;
    // remap ids to classes for collect
    card.querySelector(`#e${e.id}dur`)?.classList.add('dur');
    card.querySelector(`#e${e.id}loc`)?.classList.add('loc');
    (e.params||[]).forEach(p=>{
      const el=card.querySelector(`#e${e.id}${p.key}`);
      if(el && el.type!=='checkbox'){ el.classList.add('param'); el.dataset.key=p.key; }
      if(el && el.type==='checkbox'){ el.classList.add('param'); }
    });
    host.appendChild(card);
    card.querySelector('.btn-dis').onclick=()=>{
      const btn=card.querySelector('.btn-dis');
      btn.classList.toggle('on-dis');
      patchEffect(e.id, {disabled: btn.classList.contains('on-dis')});
    };
    card.querySelector('.btn-solo').onclick=()=>{
      const btn=card.querySelector('.btn-solo');
      const turningOn=!btn.classList.contains('on-solo');
      postSolo(turningOn ? e.id : -1).catch(err => $('fx-status').textContent=String(err));
    };
    const dur=card.querySelector('.dur');
    const loc=card.querySelector('.loc');
    if(dur) bindSlider(dur, () => patchEffect(e.id, {durationSec: Number(dur.value)}));
    if(loc) bindSlider(loc, () => patchEffect(e.id, {localIntensity: Number(loc.value)}));
    card.querySelectorAll('input[type=range].param').forEach(el=>{
      bindSlider(el, () => patchEffect(e.id, {[el.dataset.key]: Number(el.value)}));
    });
    card.querySelectorAll('input[type=checkbox].param').forEach(el=>{
      el.addEventListener('change', () => patchEffect(e.id, {[el.dataset.key]: el.checked?1:0}));
    });
    card.querySelectorAll('.choice').forEach(box=>{
      box.querySelectorAll('button').forEach(b=>{
        b.onclick=()=>{
          box.dataset.value=b.dataset.i;
          box.querySelectorAll('button').forEach(o=>o.classList.toggle('on', o===b));
          patchEffect(e.id, {[box.dataset.key]: Number(b.dataset.i)});
        };
      });
    });
    if(e.id===3) linkMinMax(card, e.id, 'p1', 'p2');
  });
  renderRanges(data);
  suppressLive=false;
}

// Keeps a minimum slider at or below its maximum: dragging one past the other pushes it along.
function linkMinMax(card, id, loKey, hiKey){
  const lo=card.querySelector(`#e${id}${loKey}`), hi=card.querySelector(`#e${id}${hiKey}`);
  if(!lo || !hi) return;
  const sync=(moved, other, otherKey, pushUp)=>{
    const m=Number(moved.value), o=Number(other.value);
    if(pushUp ? m>o : m<o){
      other.value=m;
      const v=$('val-'+other.id); if(v) v.textContent=other.value;
      patchEffect(id, {[otherKey]: Number(other.value)});
    }
  };
  lo.addEventListener('input', ()=>sync(lo, hi, hiKey, true));
  hi.addEventListener('input', ()=>sync(hi, lo, loKey, false));
}

function showToast(text, isErr){
  const t=$('toast'); if(!t) return;
  t.textContent=text; t.classList.toggle('err', !!isErr); t.classList.add('show');
  clearTimeout(showToast.timer);
  showToast.timer=setTimeout(()=>t.classList.remove('show'), 2200);
}

function renderRanges(data){
  const host=$('ranges-list'); if(!host) return;
  const br=data.globalBrightnessRange||{min:0,max:100};
  const wr=data.whitePercentRange||{min:0,max:100};
  let html=`<div class="range-edit"><h4>Overall brightness slider limits</h4>
    <div><label class="row"><span>Min %</span></label><input id="gbr-min" type="number" step="1" value="${br.min}"></div>
    <div><label class="row"><span>Max %</span></label><input id="gbr-max" type="number" step="1" value="${br.max}"></div></div>
    <div class="range-edit"><h4>White / Yellow mix slider limits</h4>
    <div><input id="wpr-min" type="number" step="1" value="${wr.min}"><div class="hint">min white %</div></div>
    <div><input id="wpr-max" type="number" step="1" value="${wr.max}"><div class="hint">max white %</div></div></div>`;
  data.effects.forEach(e=>{
    const dr=e.durationRange||{min:1,max:600};
    const lr=e.localIntensityRange||{min:0,max:100};
    html += `<div class="card range-card" data-id="${e.id}"><h3>${e.id+1}. ${e.name}</h3>
      <div class="range-edit"><h4>Play duration (seconds)</h4>
        <div><input data-r="dur-min" type="number" value="${dr.min}"><div class="hint">min</div></div>
        <div><input data-r="dur-max" type="number" value="${dr.max}"><div class="hint">max</div></div></div>
      <div class="range-edit"><h4>Effect brightness (%)</h4>
        <div><input data-r="loc-min" type="number" value="${lr.min}"><div class="hint">min</div></div>
        <div><input data-r="loc-max" type="number" value="${lr.max}"><div class="hint">max</div></div></div>`;
    (e.params||[]).forEach(p=>{
      if(p.checkbox || p.choices) return;
      html += `<div class="range-edit"><h4>${p.label}</h4>
        <div><input data-r="${p.key}-min" type="number" step="any" value="${p.min}"><div class="hint">min</div></div>
        <div><input data-r="${p.key}-max" type="number" step="any" value="${p.max}"><div class="hint">max</div></div></div>`;
    });
    html += `</div>`;
  });
  host.innerHTML=html;
  // Range limits only persist on Save — no live spam.
}

async function loadStatus(){
  const s = await api('/api/status');
  if(s.fw) $('fw-label').textContent = 'fw '+s.fw;
  $('mdns-hint').textContent = s.mdns || 'http://xmas.local/';
  let ap = s.apEnabled
    ? `Setup hotspot ON — join ${s.apSsid}, open http://${s.apIp}/\nClients connected: ${s.apClients}`
    : `Setup hotspot OFF\nHold the button at power-on for 2s (3 light pulses) to enable it temporarily.`;
  ap += `\nHome Wi‑Fi: ${s.staStatus}` + (s.staIp?` — http://${s.staIp}/`:'') + (s.mdns?`\nName: ${s.mdns}`:'');
  if(s.freeHeap!=null) ap += `\nMemory free: ${s.freeHeap} (min ${s.minFreeHeap}) · last reset: ${s.resetReason||'?'}`;
  $('ap-status').textContent = ap;
  const cl = $('crash-log');
  if(cl){
    const rows = s.crashLog||[];
    cl.textContent = rows.length
      ? rows.map((e,i)=>`${i+1}. ${e.reason} · fw ${e.fw} · heap ${e.freeHeap} (min ${e.minFreeHeap})`).join('\n')
      : 'No watchdog/brownout/panic restarts recorded yet.';
  }
  $('sta-ena').checked=!!s.staEnabled; $('ssid').value=s.staSsid||'';
  $('dhcp').checked=!!s.useDhcp; $('ip').value=s.ip||''; $('gw').value=s.gateway||'';
  $('mask').value=s.subnet||''; $('dns').value=s.dns||'';
  $('static-fields').style.display = $('dhcp').checked ? 'none':'grid';
  if(s.paused) $('now-playing').textContent='Paused — lights off';
  else if(s.currentEffect<0) $('now-playing').textContent='Nothing playing';
  else $('now-playing').textContent = `${s.currentName} [${s.autoCycle?'auto-cycle':'solo #'+(s.soloIndex+1)}]${s.fading?' (fading…)':''}`;
}
$('dhcp').onchange = () => { $('static-fields').style.display = $('dhcp').checked ? 'none':'grid'; };
function renderMaxDuty(pct){
  $('max-duty-wrap').innerHTML = sliderField({
    id:'max-duty', label:'Maximum on-time', unit:'%',
    help:'Absolute hardware limit for how long the LEDs can be driven within each PWM cycle. 100% means a single color can stay fully on for the whole cycle. Higher values mean higher peak current — raise carefully after measuring.',
    min:5, max:100, step:1, value:pct
  });
  bindSlider($('max-duty'));
}
async function loadShow(){
  // Sequential on purpose — parallel GETs wedge the ESP32 web server.
  const data = await api('/api/show');
  const meta = await api('/api/meta');
  effectMeta = meta;
  data.effects = data.effects.map((e,i)=>mergeEffect(e, meta[i]||{name:'?',blurb:'',params:[]}));
  renderEffects(data);
  renderMaxDuty(data.maxDutyPercent ?? 90);
}
$('apply-colors').onclick = async () => {
  try{
    await api('/api/colors', {
      method:'POST',
      headers:{'Content-Type':'application/json'},
      body: JSON.stringify({swapColors: !!$('swap-colors').checked, whitePercent: Number($('mix')?$('mix').value:50)})
    });
    $('colors-status').textContent = 'Saved color settings.';
  }catch(e){ $('colors-status').textContent=String(e); }
};
$('apply-max-duty').onclick = async () => {
  const v = Number($('max-duty').value);
  const ok = confirm(
    `Set hardware brightness limit to ${v}%?\n\n` +
    `This raises or lowers the maximum LED on-time (scope duty cycle). ` +
    `Higher values increase peak current and heat. Continue?`
  );
  if(!ok) return;
  try{
    await api('/api/max-duty', {
      method:'POST',
      headers:{'Content-Type':'application/json'},
      body: JSON.stringify({maxDutyPercent: v})
    });
    $('max-duty-status').textContent = `Saved: hardware limit ${v}%`;
    await loadStatus();
  }catch(e){ $('max-duty-status').textContent=String(e); }
};
$('save-show').onclick = async () => {
  const btn=$('save-show'), st=$('fx-status');
  if(btn.disabled) return;
  btn.disabled=true; btn.textContent='Saving…';
  st.classList.remove('ok','err'); st.textContent='Saving to memory…';
  try{
    await api('/api/show',{method:'POST', headers:{'Content-Type':'application/json'}, body:JSON.stringify(collectShow(true))});
    await api('/api/show/save',{method:'POST'});
    const at=new Date().toLocaleTimeString([], {hour:'2-digit',minute:'2-digit'});
    btn.textContent='Saved ✓';
    st.classList.add('ok'); st.textContent=`Saved to memory at ${at}. These settings will come back after a restart.`;
    showToast('Saved to memory ✓');
  }catch(e){
    btn.textContent='Save failed';
    st.classList.add('err'); st.textContent='Not saved: '+String(e);
    showToast('Save failed — try again', true);
  }
  setTimeout(()=>{ btn.disabled=false; btn.textContent='Save to memory'; }, 1800);
};
$('skip').onclick = async () => { try{ await api('/api/skip',{method:'POST'}); await loadStatus(); }catch(e){ $('fx-status').textContent=String(e);} };
$('refresh').onclick = () => loadStatus();
$('ap-on').onclick = async () => { try{ await api('/api/ap',{method:'POST', headers:{'Content-Type':'application/json'}, body:'{"on":true}'}); await loadStatus(); }catch(e){} };
$('ap-off').onclick = async () => { try{ await api('/api/ap',{method:'POST', headers:{'Content-Type':'application/json'}, body:'{"on":false}'}); await loadStatus(); }catch(e){} };
$('save-wifi').onclick = async () => {
  const body={staEnabled:$('sta-ena').checked, ssid:$('ssid').value, password:$('pass').value, useDhcp:$('dhcp').checked, ip:$('ip').value, gateway:$('gw').value, subnet:$('mask').value, dns:$('dns').value};
  try{
    await api('/api/wifi',{method:'POST', headers:{'Content-Type':'application/json'}, body:JSON.stringify(body)});
    $('pass').value=''; setTimeout(()=>loadStatus().catch(()=>{}), 1500);
  }catch(e){ alert(String(e)); }
};
$('upload').onclick = async () => {
  const f=$('fw').files[0]; if(!f) return alert('Choose a .bin');
  $('ota-status').textContent='Uploading…';
  const fd=new FormData(); fd.append('firmware', f, f.name);
  const r=await fetch('/api/ota',{method:'POST', body:fd});
  $('ota-status').textContent=await r.text();
  if(r.ok) setTimeout(()=>location.reload(), 4000);
};
loadStatus().then(()=>loadShow()).catch(e=>$('ap-status').textContent=String(e));
setInterval(()=>{
  if(!$('panel-fx').classList.contains('active')) return;
  if(Date.now() < dragQuietUntil) return; // don't fight slider patches for heap/Wi‑Fi
  loadStatus().catch(()=>{});
}, 5000);
</script>
</body>
</html>)HTML";
  g_server.send_P(200, "text/html", page);
}

void handleStatus() {
  touchActivity();
  sendPlain(200, "application/json", statusJson());
}

void handleShowGet() {
  touchActivity();
  if (ESP.getFreeHeap() < 12000) {
    sendPlain(503, "text/plain", "Low memory");
    return;
  }
  sendPlain(200, "application/json", showJson());
}

void handleMetaGet() {
  touchActivity();
  buildMetaJsonOnce();
  sendPlain(200, "application/json", g_metaJson);
}

void handleShowLive() {
  touchActivity();
  String err;
  if (!applyShowJson(g_server.arg("plain"), err)) {
    sendPlain(400, "text/plain", err);
    return;
  }
  sendPlain(200, "application/json", liveAckJson());
  yield();
}

void handleSolo() {
  touchActivity();
  const String body = g_server.arg("plain");
  float idF = -1;
  if (!jsonFindNumber(body, "id", idF)) {
    sendPlain(400, "text/plain", "id required");
    return;
  }
  // Queue for loop() so we ACK the TCP request before switching effects / PWM.
  g_soloPendingId = static_cast<int>(lroundf(idF));
  g_soloPending = true;
  // Optimistic settings update so the ack matches what Solo will become.
  if (g_soloPendingId < 0 || g_soloPendingId >= EFFECT_COUNT) {
    Settings::clearSolo();
  } else {
    Settings::setSolo(static_cast<uint8_t>(g_soloPendingId));
  }
  sendPlain(200, "application/json", liveAckJson());
  yield();
}

void handleEffectPatch() {
  touchActivity();
  const String body = g_server.arg("plain");
  float idF = 0;
  if (!jsonFindNumber(body, "id", idF)) {
    sendPlain(400, "text/plain", "id required");
    return;
  }
  const int id = static_cast<int>(lroundf(idF));
  if (id < 0 || id >= EFFECT_COUNT) {
    sendPlain(400, "text/plain", "bad id");
    return;
  }
  EffectSettings& e = Settings::show().effects[id];
  bool needReload = false;
  bool dis = false;
  if (jsonFindBool(body, "disabled", dis)) {
    e.disabled = dis;
    needReload = true;
  }
  float v = 0;
  if (jsonFindNumber(body, "durationSec", v)) {
    e.durationSec = static_cast<uint16_t>(constrain(
        lroundf(v), EFFECT_DURATION_MIN_SEC, EFFECT_DURATION_MAX_SEC));
  }
  if (jsonFindNumber(body, "localIntensity", v)) {
    e.localIntensity = static_cast<uint8_t>(constrain(lroundf(v), 0, 100));
  }
  for (uint8_t p = 0; p < EFFECT_PARAM_COUNT; ++p) {
    char key[4] = {'p', static_cast<char>('0' + p), 0, 0};
    if (jsonFindNumber(body, key, v)) {
      effectParam(e, p) = v;
    }
  }
  if (needReload) {
    Effect::reloadFromSettings();
  }
  sendPlain(200, "application/json", liveAckJson());
  yield();
}

void handleBrightness() {
  touchActivity();
  const String body = g_server.arg("plain");
  float v = 0;
  if (jsonFindNumber(body, "globalBrightness", v)) {
    Settings::show().globalBrightness =
        static_cast<uint8_t>(constrain(lroundf(v), 0, 100));
  }
  sendPlain(200, "application/json", liveAckJson());
  yield();
}

void handleMix() {
  touchActivity();
  const String body = g_server.arg("plain");
  float v = 0;
  if (jsonFindNumber(body, "whitePercent", v)) {
    Settings::show().whitePercent =
        static_cast<uint8_t>(constrain(lroundf(v), 0, 100));
  }
  sendPlain(200, "application/json", liveAckJson());
  yield();
}

void handleColors() {
  touchActivity();
  const String body = g_server.arg("plain");
  bool swap = Settings::show().swapColors;
  if (jsonFindBool(body, "swapColors", swap)) {
    Settings::show().swapColors = swap;
  }
  float v = 0;
  if (jsonFindNumber(body, "whitePercent", v)) {
    Settings::show().whitePercent =
        static_cast<uint8_t>(constrain(lroundf(v), 0, 100));
  }
  if (!Settings::saveShow()) {
    sendPlain(500, "text/plain", "Failed to save");
    return;
  }
  sendPlain(200, "application/json", statusJson());
}

void handleShowSave() {
  touchActivity();
  if (!Settings::saveShow()) {
    sendPlain(500, "text/plain", "Failed to save");
    return;
  }
  sendPlain(200, "text/plain", "OK");
}

void handleMaxDuty() {
  touchActivity();
  JsonDocument doc;
  if (deserializeJson(doc, g_server.arg("plain"))) {
    sendPlain(400, "text/plain", "Bad JSON");
    return;
  }
  if (!doc["maxDutyPercent"].is<int>() && !doc["maxDutyPercent"].is<float>()) {
    sendPlain(400, "text/plain", "maxDutyPercent required");
    return;
  }
  const int v = static_cast<int>(lroundf(doc["maxDutyPercent"].as<float>()));
  Settings::show().maxDutyPercent = static_cast<uint8_t>(
      constrain(v, MAX_DUTY_PERCENT_MIN, MAX_DUTY_PERCENT_MAX));
  if (!Settings::saveShow()) {
    sendPlain(500, "text/plain", "Failed to save");
    return;
  }
  Serial.printf("Hardware max duty set to %u%%\n", Settings::showConst().maxDutyPercent);
  sendPlain(200, "application/json", statusJson());
}

void handleSkip() {
  touchActivity();
  Effect::skipToNext();
  sendPlain(200, "application/json", statusJson());
}

void handleAp() {
  touchActivity();
  JsonDocument doc;
  deserializeJson(doc, g_server.arg("plain"));
  if (doc["on"].is<bool>() && doc["on"].as<bool>()) {
    WifiCtrl::startAccessPoint();
  } else {
    WifiCtrl::stopAccessPoint();
  }
  sendPlain(200, "application/json", statusJson());
}

String jsonGetString(const String& body, const char* key, const String& fallback = "") {
  const String needle = String("\"") + key + "\":";
  const int start = body.indexOf(needle);
  if (start < 0) {
    return fallback;
  }
  int i = start + needle.length();
  while (i < static_cast<int>(body.length()) && body[i] == ' ') {
    ++i;
  }
  if (i >= static_cast<int>(body.length())) {
    return fallback;
  }
  if (body[i] == '"') {
    ++i;
    String out;
    while (i < static_cast<int>(body.length())) {
      const char c = body[i++];
      if (c == '\\' && i < static_cast<int>(body.length())) {
        out += body[i++];
        continue;
      }
      if (c == '"') {
        break;
      }
      out += c;
    }
    return out;
  }
  if (body.startsWith("true", i)) {
    return "true";
  }
  if (body.startsWith("false", i)) {
    return "false";
  }
  return fallback;
}

bool jsonGetBool(const String& body, const char* key, bool fallback) {
  const String v = jsonGetString(body, key, fallback ? "true" : "false");
  if (v == "true") {
    return true;
  }
  if (v == "false") {
    return false;
  }
  return fallback;
}

void handleWifiPost() {
  touchActivity();
  const String body = g_server.arg("plain");
  WifiSettings& w = Settings::wifi();
  w.staEnabled = jsonGetBool(body, "staEnabled", w.staEnabled);
  w.useDhcp = jsonGetBool(body, "useDhcp", w.useDhcp);
  const String ssid = jsonGetString(body, "ssid", w.ssid);
  strncpy(w.ssid, ssid.c_str(), sizeof(w.ssid) - 1);
  w.ssid[sizeof(w.ssid) - 1] = '\0';
  const String pass = jsonGetString(body, "password", "");
  if (pass.length() > 0) {
    strncpy(w.password, pass.c_str(), sizeof(w.password) - 1);
    w.password[sizeof(w.password) - 1] = '\0';
  }
  const String ip = jsonGetString(body, "ip", w.ip);
  const String gw = jsonGetString(body, "gateway", w.gateway);
  const String mask = jsonGetString(body, "subnet", w.subnet);
  const String dns = jsonGetString(body, "dns", w.dns);
  strncpy(w.ip, ip.c_str(), sizeof(w.ip) - 1);
  strncpy(w.gateway, gw.c_str(), sizeof(w.gateway) - 1);
  strncpy(w.subnet, mask.c_str(), sizeof(w.subnet) - 1);
  strncpy(w.dns, dns.c_str(), sizeof(w.dns) - 1);
  w.ip[sizeof(w.ip) - 1] = '\0';
  w.gateway[sizeof(w.gateway) - 1] = '\0';
  w.subnet[sizeof(w.subnet) - 1] = '\0';
  w.dns[sizeof(w.dns) - 1] = '\0';
  if (!Settings::saveWifi()) {
    sendPlain(500, "text/plain", "Failed to save settings");
    return;
  }
  sendPlain(200, "application/json", statusJson());
  delay(50);
  WifiCtrl::applyStation();
}

void handleOtaUpload() {
  touchActivity();
  HTTPUpload& upload = g_server.upload();
  if (upload.status == UPLOAD_FILE_START) {
    g_otaSuccess = false;
    g_otaError = "";
    if (!Update.begin(UPDATE_SIZE_UNKNOWN)) {
      g_otaError = "Update.begin failed";
      Update.printError(Serial);
    }
  } else if (upload.status == UPLOAD_FILE_WRITE) {
    if (g_otaError.length() == 0 &&
        Update.write(upload.buf, upload.currentSize) != upload.currentSize) {
      g_otaError = "Update.write failed";
      Update.printError(Serial);
    }
  } else if (upload.status == UPLOAD_FILE_END) {
    if (g_otaError.length() == 0 && Update.end(true)) {
      g_otaSuccess = true;
    } else if (g_otaError.length() == 0) {
      g_otaError = "Update.end failed";
    }
  } else if (upload.status == UPLOAD_FILE_ABORTED) {
    Update.abort();
    g_otaError = "Upload aborted";
  }
}

void handleOtaDone() {
  touchActivity();
  if (g_otaSuccess) {
    sendPlain(200, "text/plain", "OK — rebooting");
    delay(400);
    ESP.restart();
    return;
  }
  sendPlain(500, "text/plain", g_otaError.length() ? g_otaError : "OTA failed");
}

void handleNotFound() {
  touchActivity();
  sendPlain(404, "text/plain", "Not found");
}

}  // namespace

void begin() {
  buildMetaJsonOnce();
  g_server.on("/", HTTP_GET, handleRoot);
  g_server.on("/api/status", HTTP_GET, handleStatus);
  g_server.on("/api/meta", HTTP_GET, handleMetaGet);
  g_server.on("/api/show", HTTP_GET, handleShowGet);
  g_server.on("/api/show", HTTP_POST, handleShowLive);
  g_server.on("/api/show/save", HTTP_POST, handleShowSave);
  g_server.on("/api/max-duty", HTTP_POST, handleMaxDuty);
  g_server.on("/api/solo", HTTP_POST, handleSolo);
  g_server.on("/api/effect", HTTP_POST, handleEffectPatch);
  g_server.on("/api/brightness", HTTP_POST, handleBrightness);
  g_server.on("/api/mix", HTTP_POST, handleMix);
  g_server.on("/api/colors", HTTP_POST, handleColors);
  g_server.on("/api/skip", HTTP_POST, handleSkip);
  g_server.on("/api/ap", HTTP_POST, handleAp);
  g_server.on("/api/wifi", HTTP_POST, handleWifiPost);
  g_server.on("/api/ota", HTTP_POST, handleOtaDone, handleOtaUpload);
  g_server.onNotFound(handleNotFound);
  g_server.begin();
  Serial.printf("Web UI on port %u (fw %s)\n", WEB_PORT, FIRMWARE_VERSION);
}

void loop() {
  const uint32_t now = millis();
  if (g_lastLoopMs != 0) {
    const uint32_t gap = now - g_lastLoopMs;
    if (gap > g_maxLoopGapMs) {
      g_maxLoopGapMs = gap;
    }
  }
  g_lastLoopMs = now;
  g_server.handleClient();
  if (g_soloPending) {
    g_soloPending = false;
    const int id = g_soloPendingId;
    Effect::setSoloMode(id);
  }
}

}  // namespace WebUi
