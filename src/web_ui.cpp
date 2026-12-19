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
#include "sequence.h"
#include "settings.h"
#include "web_page.h"
#include "wifi_ctrl.h"

namespace WebUi {

namespace {

WebServer g_server(WEB_PORT);
bool g_otaSuccess = false;
String g_otaError;
String g_typesJson;  // built once at boot from effect_meta
uint32_t g_lastLoopMs = 0;
uint32_t g_maxLoopGapMs = 0;

void sendText(int code, const char* type, const String& body) {
  g_server.sendHeader("Connection", "close");
  g_server.send(code, type, body);
}

void sendJson(const String& body) {
  sendText(200, "application/json", body);
}

void sendError(int code, const String& msg) {
  sendText(code, "text/plain", msg);
}

bool parseBody(JsonDocument& doc) {
  if (deserializeJson(doc, g_server.arg("plain"))) {
    sendError(400, "Bad JSON");
    return false;
  }
  return true;
}

bool isNumber(JsonVariantConst v) {
  return v.is<float>() || v.is<int>() || v.is<long>() || v.is<double>();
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
  const HardwareSettings& hw = Settings::hardwareConst();
  JsonDocument doc;
  doc["fw"] = FIRMWARE_VERSION;
  doc["uptimeSec"] = millis() / 1000UL;
  doc["maxLoopGapMs"] = g_maxLoopGapMs;
  g_maxLoopGapMs = 0;
  doc["freeHeap"] = ESP.getFreeHeap();
  doc["minFreeHeap"] = ESP.getMinFreeHeap();
  doc["resetReason"] = resetReasonText();
  doc["apEnabled"] = WifiCtrl::accessPointEnabled();
  doc["apSsid"] = AP_SSID;
  doc["apIp"] = WifiCtrl::softApIp();
  doc["apClients"] = WifiCtrl::apClientCount();
  doc["staEnabled"] = w.staEnabled;
  doc["staSsid"] = String(w.ssid);
  doc["useDhcp"] = w.useDhcp;
  doc["ip"] = String(w.ip);
  doc["gateway"] = String(w.gateway);
  doc["subnet"] = String(w.subnet);
  doc["dns"] = String(w.dns);
  doc["staStatus"] = staStatusText(WifiCtrl::stationStatus());
  doc["staIp"] = WifiCtrl::stationIp();
  doc["staRssi"] = WifiCtrl::stationRssi();
  doc["mdns"] = String("http://") + MDNS_HOSTNAME + ".local/";
  doc["on"] = Effect::isOn();
  const int playing = Effect::currentIndex();
  doc["playingIndex"] = playing;
  doc["playingUid"] = playing >= 0 ? Sequence::entry(playing).uid : 0;
  doc["currentName"] = Effect::currentName();
  doc["fading"] = Effect::isFading();
  doc["soloIndex"] = Sequence::soloIndex();
  doc["dirty"] = Sequence::dirty();
  doc["rev"] = Sequence::structureRev();
  doc["entryCount"] = Sequence::count();
  doc["globalBrightness"] = Sequence::globalBrightness();
  doc["whitePercent"] = Sequence::whitePercent();
  doc["maxDutyPercent"] = hw.maxDutyPercent;
  doc["swapColors"] = hw.swapColors;
  doc["brightnessGamma"] = hw.brightnessGamma;
  doc["crashLog"] = serialized(CrashLog::toJson());
  String out;
  serializeJson(doc, out);
  return out;
}

String okJson() {
  String j = "{\"ok\":true,\"dirty\":";
  j += Sequence::dirty() ? "true" : "false";
  j += ",\"soloIndex\":";
  j += String(Sequence::soloIndex());
  j += '}';
  return j;
}

void buildTypesJsonOnce() {
  if (g_typesJson.length()) {
    return;
  }
  JsonDocument doc;
  doc["format"] = "xmas-sequence";
  doc["version"] = 1;
  doc["maxEntries"] = SEQ_MAX_ENTRIES;
  doc["maxNameLength"] = SEQ_NAME_MAX;
  JsonObject dur = doc["durationSec"].to<JsonObject>();
  dur["min"] = EFFECT_DURATION_MIN_SEC;
  dur["max"] = EFFECT_DURATION_MAX_SEC;
  JsonArray types = doc["types"].to<JsonArray>();
  char buf[24];
  for (uint8_t t = 0; t < EFFECT_TYPE_COUNT; ++t) {
    const EffectMeta& m = effectMeta(t);
    JsonObject o = types.add<JsonObject>();
    o["type"] = m.key;
    o["name"] = m.name;
    o["blurb"] = m.blurb;
    JsonObject def = o["defaults"].to<JsonObject>();
    def["durationSec"] = m.defDurationSec;
    def["brightness"] = m.defBrightness;
    JsonArray ps = o["params"].to<JsonArray>();
    for (uint8_t p = 0; p < m.paramCount; ++p) {
      const EffectParamMeta& pm = m.params[p];
      JsonObject po = ps.add<JsonObject>();
      po["key"] = pm.key;
      po["label"] = pm.label;
      po["unit"] = pm.unit;
      po["help"] = pm.help;
      if (pm.checkbox) {
        po["kind"] = "toggle";
        po["default"] = pm.def >= 0.5f;
      } else if (pm.choiceKeys != nullptr) {
        po["kind"] = "choice";
        JsonArray ck = po["choices"].to<JsonArray>();
        JsonArray cl = po["choiceLabels"].to<JsonArray>();
        for (int i = static_cast<int>(pm.minV); i <= static_cast<int>(pm.maxV); ++i) {
          choiceAt(pm.choiceKeys, i, buf, sizeof(buf));
          ck.add(String(buf));
          choiceAt(pm.choices, i, buf, sizeof(buf));
          cl.add(String(buf));
        }
        choiceAt(pm.choiceKeys, static_cast<int>(pm.def), buf, sizeof(buf));
        po["default"] = String(buf);
      } else {
        po["kind"] = "number";
        po["min"] = pm.minV;
        po["max"] = pm.maxV;
        po["step"] = pm.step;
        po["default"] = pm.def;
      }
    }
  }
  serializeJson(doc, g_typesJson);
}

void appendRange(JsonObject o, const SliderRange& r) {
  o["min"] = r.minV;
  o["max"] = r.maxV;
}

void readRange(JsonVariantConst v, SliderRange& r) {
  if (!v.is<JsonObjectConst>()) {
    return;
  }
  if (isNumber(v["min"])) {
    r.minV = v["min"].as<float>();
  }
  if (isNumber(v["max"])) {
    r.maxV = v["max"].as<float>();
  }
  if (r.maxV < r.minV) {
    const float t = r.minV;
    r.minV = r.maxV;
    r.maxV = t;
  }
}

String limitsJson() {
  JsonDocument doc;
  appendRange(doc["globalBrightness"].to<JsonObject>(), Sequence::brightnessLimits());
  appendRange(doc["whitePercent"].to<JsonObject>(), Sequence::mixLimits());
  JsonObject types = doc["types"].to<JsonObject>();
  for (uint8_t t = 0; t < EFFECT_TYPE_COUNT; ++t) {
    const EffectMeta& m = effectMeta(t);
    const TypeLimits& l = Sequence::limits(t);
    JsonObject o = types[m.key].to<JsonObject>();
    appendRange(o["durationSec"].to<JsonObject>(), l.duration);
    appendRange(o["brightness"].to<JsonObject>(), l.brightness);
    JsonObject ps = o["params"].to<JsonObject>();
    for (uint8_t p = 0; p < m.paramCount; ++p) {
      if (!m.params[p].checkbox && m.params[p].choiceKeys == nullptr) {
        appendRange(ps[m.params[p].key].to<JsonObject>(), l.p[p]);
      }
    }
  }
  String out;
  serializeJson(doc, out);
  return out;
}

// Live edit of one entry's value. Accepts the same names and values as the file format.
bool applyParam(SeqEntry& e, uint8_t p, JsonVariantConst val) {
  const EffectParamMeta& pm = effectMeta(e.type).params[p];
  if (pm.checkbox) {
    if (val.is<bool>()) {
      e.p[p] = val.as<bool>() ? 1.0f : 0.0f;
      return true;
    }
    if (isNumber(val)) {
      e.p[p] = val.as<float>() >= 0.5f ? 1.0f : 0.0f;
      return true;
    }
    return false;
  }
  if (pm.choiceKeys != nullptr) {
    int idx = -1;
    if (val.is<const char*>()) {
      idx = choiceIndex(pm.choiceKeys, val.as<const char*>());
    } else if (isNumber(val)) {
      idx = val.as<int>();
    }
    if (idx < static_cast<int>(pm.minV) || idx > static_cast<int>(pm.maxV)) {
      return false;
    }
    e.p[p] = static_cast<float>(idx);
    return true;
  }
  if (!isNumber(val)) {
    return false;
  }
  e.p[p] = Sequence::clampParam(e.type, p, val.as<float>());
  return true;
}

int indexFromUid(JsonVariantConst v) {
  if (!isNumber(v) || v.as<long>() <= 0 || v.as<long>() > 0xFFFF) {
    return -1;
  }
  return Sequence::indexOfUid(static_cast<uint16_t>(v.as<long>()));
}

// ---------------------------------------------------------------- handlers

void handleRoot() {
  g_server.sendHeader("Cache-Control", "no-store, no-cache, must-revalidate, max-age=0");
  g_server.sendHeader("Pragma", "no-cache");
  g_server.sendHeader("Expires", "0");
  g_server.send_P(200, "text/html", kIndexHtml);
}

void handleStatus() {
  sendJson(statusJson());
}

void handleTypes() {
  buildTypesJsonOnce();
  sendJson(g_typesJson);
}

void handleSequenceGet() {
  const bool ui = g_server.hasArg("ui");
  const bool pretty = g_server.hasArg("pretty");
  if (g_server.hasArg("download")) {
    g_server.sendHeader("Content-Disposition", "attachment; filename=\"xmas-sequence.json\"");
  }
  sendJson(Sequence::toJson(ui, pretty));
}

void handleSequencePost() {
  const bool checkOnly = g_server.hasArg("check");
  const bool alsoSave = g_server.hasArg("save");
  String report;
  const bool ok = Sequence::importJson(g_server.arg("plain"), !checkOnly, report);
  if (ok && !checkOnly && alsoSave) {
    String err;
    const bool saved = Sequence::save(err);
    report.remove(report.length() - 1);  // reopen the object
    report += ",\"saved\":";
    report += saved ? "true" : "false";
    if (!saved) {
      report += ",\"saveError\":\"";
      report += err;
      report += '"';
    }
    report += '}';
  }
  sendText(ok ? 200 : 422, "application/json", report);
}

void handleEntry() {
  JsonDocument doc;
  if (!parseBody(doc)) {
    return;
  }
  const int idx = indexFromUid(doc["uid"]);
  if (idx < 0) {
    sendError(404, "Entry not found — reload the page");
    return;
  }
  SeqEntry& e = Sequence::entry(static_cast<uint8_t>(idx));
  if (doc["name"].is<const char*>()) {
    strncpy(e.name, doc["name"].as<const char*>(), SEQ_NAME_MAX);
    e.name[SEQ_NAME_MAX] = '\0';
  }
  if (doc["disabled"].is<bool>()) {
    e.disabled = doc["disabled"].as<bool>();
  }
  if (isNumber(doc["durationSec"])) {
    e.durationSec = static_cast<uint16_t>(constrain(lroundf(doc["durationSec"].as<float>()),
                                                    EFFECT_DURATION_MIN_SEC,
                                                    EFFECT_DURATION_MAX_SEC));
  }
  if (isNumber(doc["brightness"])) {
    e.brightness =
        static_cast<uint8_t>(constrain(lroundf(doc["brightness"].as<float>()), 0, 100));
  }
  if (doc["params"].is<JsonObjectConst>()) {
    for (JsonPairConst kv : doc["params"].as<JsonObjectConst>()) {
      const int p = effectParamIndex(e.type, kv.key().c_str());
      if (p >= 0) {
        applyParam(e, static_cast<uint8_t>(p), kv.value());
      }
    }
  }
  Sequence::markDirty();
  sendJson(okJson());
}

void handleSeqOp() {
  JsonDocument doc;
  if (!parseBody(doc)) {
    return;
  }
  const char* op = doc["op"] | "";
  const int idx = indexFromUid(doc["uid"]);
  int focus = idx;
  bool ok = true;
  String err;
  if (strcmp(op, "add") == 0) {
    const int type = effectTypeFromName(doc["type"] | "");
    if (type < 0) {
      ok = false;
      err = "Unknown effect type";
    } else {
      // After the given entry, or at the end when none is given.
      const int after = idx >= 0 ? idx : static_cast<int>(Sequence::count()) - 1;
      focus = Sequence::add(static_cast<uint8_t>(type), after);
      if (focus < 0) {
        ok = false;
        err = String("The sequence is full (") + SEQ_MAX_ENTRIES + " entries)";
      }
    }
  } else if (strcmp(op, "remove") == 0) {
    ok = Sequence::remove(idx);
    focus = -1;
  } else if (strcmp(op, "move") == 0) {
    const int to = doc["to"] | -1;
    ok = Sequence::move(idx, to);
    focus = ok ? to : idx;
  } else if (strcmp(op, "duplicate") == 0) {
    focus = Sequence::duplicate(idx);
    if (focus < 0) {
      ok = false;
      err = idx < 0 ? "Entry not found" : "The sequence is full";
    }
  } else if (strcmp(op, "type") == 0) {
    const int type = effectTypeFromName(doc["type"] | "");
    ok = type >= 0 && Sequence::changeType(idx, static_cast<uint8_t>(type));
  } else if (strcmp(op, "factory") == 0) {
    Sequence::resetToFactory();
    focus = -1;
  } else {
    ok = false;
    err = "Unknown operation";
  }
  if (!ok) {
    sendError(400, err.length() ? err : String("Entry not found — reload the page"));
    return;
  }
  String j = "{\"focus\":";
  j += String(focus >= 0 && focus < Sequence::count() ? Sequence::entry(focus).uid : 0);
  j += ",\"seq\":";
  j += Sequence::toJson(true);
  j += '}';
  sendJson(j);
}

void handleSolo() {
  JsonDocument doc;
  if (!parseBody(doc)) {
    return;
  }
  const int idx = indexFromUid(doc["uid"]);
  if (!Effect::isOn()) {
    Effect::setPower(true);
  }
  Effect::setSolo(idx);
  Sequence::markDirty();
  sendJson(okJson());
}

void handleNext() {
  Effect::nextMode();
  Sequence::markDirty();
  sendJson(statusJson());
}

void handleWhole() {
  Effect::playWholeSequence();
  Sequence::markDirty();
  sendJson(statusJson());
}

void handlePower() {
  JsonDocument doc;
  if (!parseBody(doc)) {
    return;
  }
  if (doc["on"].is<bool>()) {
    Effect::setPower(doc["on"].as<bool>());
  } else {
    Effect::togglePower();
  }
  sendJson(statusJson());
}

void handleBrightness() {
  JsonDocument doc;
  if (!parseBody(doc)) {
    return;
  }
  if (isNumber(doc["globalBrightness"])) {
    Sequence::setGlobalBrightness(lroundf(doc["globalBrightness"].as<float>()));
  }
  sendJson(okJson());
}

void handleMix() {
  JsonDocument doc;
  if (!parseBody(doc)) {
    return;
  }
  if (isNumber(doc["whitePercent"])) {
    Sequence::setWhitePercent(lroundf(doc["whitePercent"].as<float>()));
  }
  sendJson(okJson());
}

void handleSave() {
  String err;
  if (!Sequence::save(err)) {
    sendError(500, err);
    return;
  }
  sendJson(okJson());
}

void handleLimitsGet() {
  sendJson(limitsJson());
}

void handleLimitsPost() {
  JsonDocument doc;
  if (!parseBody(doc)) {
    return;
  }
  if (doc["reset"] | false) {
    Sequence::resetLimits();
  } else {
    readRange(doc["globalBrightness"], Sequence::brightnessLimits());
    readRange(doc["whitePercent"], Sequence::mixLimits());
    JsonObjectConst types = doc["types"].as<JsonObjectConst>();
    for (JsonPairConst kv : types) {
      const int t = effectTypeFromName(kv.key().c_str());
      if (t < 0) {
        continue;
      }
      TypeLimits& l = Sequence::limits(static_cast<uint8_t>(t));
      JsonVariantConst o = kv.value();
      readRange(o["durationSec"], l.duration);
      readRange(o["brightness"], l.brightness);
      if (o["params"].is<JsonObjectConst>()) {
        for (JsonPairConst pk : o["params"].as<JsonObjectConst>()) {
          const int p = effectParamIndex(static_cast<uint8_t>(t), pk.key().c_str());
          if (p >= 0) {
            readRange(pk.value(), l.p[p]);
          }
        }
      }
    }
  }
  if (!Sequence::saveLimits()) {
    sendError(500, "Failed to save");
    return;
  }
  sendJson(limitsJson());
}

void handleColors() {
  JsonDocument doc;
  if (!parseBody(doc)) {
    return;
  }
  if (doc["swapColors"].is<bool>()) {
    Settings::hardware().swapColors = doc["swapColors"].as<bool>();
  }
  if (!Settings::saveHardware()) {
    sendError(500, "Failed to save");
    return;
  }
  sendJson(statusJson());
}

void handleMaxDuty() {
  JsonDocument doc;
  if (!parseBody(doc)) {
    return;
  }
  if (!isNumber(doc["maxDutyPercent"])) {
    sendError(400, "maxDutyPercent required");
    return;
  }
  const int v = static_cast<int>(lroundf(doc["maxDutyPercent"].as<float>()));
  Settings::hardware().maxDutyPercent =
      static_cast<uint8_t>(constrain(v, MAX_DUTY_PERCENT_MIN, MAX_DUTY_PERCENT_MAX));
  if (!Settings::saveHardware()) {
    sendError(500, "Failed to save");
    return;
  }
  Serial.printf("Hardware max duty set to %u%%\n", Settings::hardwareConst().maxDutyPercent);
  sendJson(statusJson());
}

void handleCrashClear() {
  CrashLog::clear();
  sendJson(statusJson());
}

void handleAp() {
  JsonDocument doc;
  if (!parseBody(doc)) {
    return;
  }
  if (doc["on"] | false) {
    WifiCtrl::startAccessPoint();
  } else {
    WifiCtrl::stopAccessPoint();
  }
  sendJson(statusJson());
}

void copyText(char* dst, size_t len, JsonVariantConst v) {
  if (v.is<const char*>()) {
    strncpy(dst, v.as<const char*>(), len - 1);
    dst[len - 1] = '\0';
  }
}

void handleWifiPost() {
  JsonDocument doc;
  if (!parseBody(doc)) {
    return;
  }
  WifiSettings& w = Settings::wifi();
  const WifiSettings previous = w;
  if (doc["staEnabled"].is<bool>()) {
    w.staEnabled = doc["staEnabled"].as<bool>();
  }
  if (doc["useDhcp"].is<bool>()) {
    w.useDhcp = doc["useDhcp"].as<bool>();
  }
  copyText(w.ssid, sizeof(w.ssid), doc["ssid"]);
  if (doc["password"].is<const char*>() && strlen(doc["password"].as<const char*>()) > 0) {
    copyText(w.password, sizeof(w.password), doc["password"]);
  }
  // Empty address fields mean "leave the saved value", so a blank form
  // cannot wipe the fixed-IP settings or make the save look like a failure.
  if (doc["ip"].is<const char*>() && strlen(doc["ip"].as<const char*>()) > 0) {
    copyText(w.ip, sizeof(w.ip), doc["ip"]);
  }
  if (doc["gateway"].is<const char*>() && strlen(doc["gateway"].as<const char*>()) > 0) {
    copyText(w.gateway, sizeof(w.gateway), doc["gateway"]);
  }
  if (doc["subnet"].is<const char*>() && strlen(doc["subnet"].as<const char*>()) > 0) {
    copyText(w.subnet, sizeof(w.subnet), doc["subnet"]);
  }
  if (doc["dns"].is<const char*>() && strlen(doc["dns"].as<const char*>()) > 0) {
    copyText(w.dns, sizeof(w.dns), doc["dns"]);
  }
  if (!Settings::saveWifi()) {
    w = previous;
    const char* why = Settings::wifiSaveError();
    sendError(500, (why && why[0]) ? why : "Failed to save network settings");
    return;
  }
  sendJson(statusJson());
  delay(50);
  WifiCtrl::applyStation();
}

void handleGamma() {
  JsonDocument doc;
  if (!parseBody(doc)) {
    return;
  }
  if (!isNumber(doc["brightnessGamma"])) {
    sendError(400, "brightnessGamma required");
    return;
  }
  const float previous = Settings::hardwareConst().brightnessGamma;
  Settings::hardware().brightnessGamma = doc["brightnessGamma"].as<float>();
  if (!Settings::saveHardware()) {
    Settings::hardware().brightnessGamma = previous;
    sendError(500, "Failed to save");
    return;
  }
  sendJson(statusJson());
}

void handleOtaUpload() {
  HTTPUpload& upload = g_server.upload();
  if (upload.status == UPLOAD_FILE_START) {
    g_otaSuccess = false;
    g_otaError = "";
    if (!Update.begin(UPDATE_SIZE_UNKNOWN)) {
      g_otaError = "Update.begin failed";
      Update.printError(Serial);
    }
  } else if (upload.status == UPLOAD_FILE_WRITE) {
    WifiCtrl::noteHttpActivity();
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
  if (g_otaSuccess) {
    sendText(200, "text/plain", "OK — rebooting");
    delay(400);
    ESP.restart();
    return;
  }
  sendError(500, g_otaError.length() ? g_otaError : String("OTA failed"));
}

void handleNotFound() {
  sendError(404, "Not found");
}

}  // namespace

void begin() {
  buildTypesJsonOnce();
  g_server.addMiddleware([](WebServer& s, Middleware::Callback next) {
    char buf[28];
    snprintf(buf, sizeof(buf), "%s %s", s.method() == HTTP_GET ? "GET" : "POST",
             s.uri().c_str());
    CrashLog::noteAction(buf);
    WifiCtrl::noteHttpActivity();
    return next();
  });
  g_server.on("/", HTTP_GET, handleRoot);
  g_server.on("/api/status", HTTP_GET, handleStatus);
  g_server.on("/api/effect-types", HTTP_GET, handleTypes);
  g_server.on("/api/sequence", HTTP_GET, handleSequenceGet);
  g_server.on("/api/sequence", HTTP_POST, handleSequencePost);
  g_server.on("/api/entry", HTTP_POST, handleEntry);
  g_server.on("/api/seq-op", HTTP_POST, handleSeqOp);
  g_server.on("/api/solo", HTTP_POST, handleSolo);
  g_server.on("/api/next", HTTP_POST, handleNext);
  g_server.on("/api/skip", HTTP_POST, handleNext);
  g_server.on("/api/whole", HTTP_POST, handleWhole);
  g_server.on("/api/power", HTTP_POST, handlePower);
  g_server.on("/api/brightness", HTTP_POST, handleBrightness);
  g_server.on("/api/mix", HTTP_POST, handleMix);
  g_server.on("/api/save", HTTP_POST, handleSave);
  g_server.on("/api/limits", HTTP_GET, handleLimitsGet);
  g_server.on("/api/limits", HTTP_POST, handleLimitsPost);
  g_server.on("/api/colors", HTTP_POST, handleColors);
  g_server.on("/api/max-duty", HTTP_POST, handleMaxDuty);
  g_server.on("/api/gamma", HTTP_POST, handleGamma);
  g_server.on("/api/crash-log/clear", HTTP_POST, handleCrashClear);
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
}

}  // namespace WebUi
