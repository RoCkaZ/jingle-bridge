#include "sequence.h"

#include <ArduinoJson.h>
#include <LittleFS.h>
#include <Preferences.h>
#include <math.h>

#include "effect_meta.h"

namespace Sequence {

namespace {

constexpr char kFile[] = "/seq.json";
constexpr char kTmp[] = "/seq.tmp";
constexpr char kBad[] = "/seq.bad";
constexpr char kNs[] = "xmasseq";
constexpr char kFormat[] = "xmas-sequence";
constexpr int kFormatVersion = 1;
constexpr uint8_t kLimitsVersion = 1;
constexpr size_t kMaxReportLines = 40;

SeqEntry g_entries[SEQ_MAX_ENTRIES];
SeqEntry g_scratch[SEQ_MAX_ENTRIES];  // import target; kept off the stack
uint8_t g_count = 0;
uint16_t g_nextUid = 1;
uint16_t g_rev = 1;
int g_solo = -1;
uint8_t g_bright = 100;
uint8_t g_white = 50;
bool g_dirty = false;
bool g_fsOk = false;
bool g_modePending = false;
uint32_t g_modePendingMs = 0;

struct LimitsBlob {
  uint8_t version;
  uint8_t typeCount;
  SliderRange brightness;
  SliderRange mix;
  TypeLimits types[EFFECT_TYPE_COUNT];
};
LimitsBlob g_lim;

float clampf(float v, float lo, float hi) {
  return v < lo ? lo : (v > hi ? hi : v);
}

// Rounds float noise away so files show 0.35, not 0.349999994.
double tidy(float v) {
  return round(static_cast<double>(v) * 10000.0) / 10000.0;
}

uint16_t newUid() {
  for (;;) {
    const uint16_t u = g_nextUid++;
    if (g_nextUid == 0) {
      g_nextUid = 1;
    }
    if (u != 0 && indexOfUid(u) < 0) {
      return u;
    }
  }
}

void bumpStructure() {
  ++g_rev;
  g_dirty = true;
}

void writeMode(int value) {
  Preferences p;
  if (p.begin(kNs, false)) {
    p.putChar("mode", static_cast<int8_t>(value));
    p.end();
  }
}

bool isNumber(JsonVariantConst v) {
  return v.is<float>() || v.is<int>() || v.is<long>() || v.is<double>();
}

String typeList() {
  String s;
  for (uint8_t t = 0; t < EFFECT_TYPE_COUNT; ++t) {
    if (t) {
      s += ", ";
    }
    s += effectMeta(t).key;
  }
  return s;
}

String paramList(uint8_t type) {
  const EffectMeta& m = effectMeta(type);
  if (m.paramCount == 0) {
    return "none (this effect has no settings)";
  }
  String s;
  for (uint8_t p = 0; p < m.paramCount; ++p) {
    if (p) {
      s += ", ";
    }
    s += m.params[p].key;
  }
  return s;
}

String choiceList(const char* keys) {
  String s(keys);
  s.replace("|", ", ");
  return s;
}

String fmtNum(double v) {
  String s(v, 3);
  while (s.indexOf('.') >= 0 && (s.endsWith("0") || s.endsWith("."))) {
    const bool dot = s.endsWith(".");
    s.remove(s.length() - 1);
    if (dot) {
      break;
    }
  }
  return s;
}

void loadLimits() {
  resetLimits();
  Preferences p;
  if (!p.begin(kNs, true)) {
    return;
  }
  LimitsBlob tmp;
  if (p.getBytesLength("lim") == sizeof(tmp) &&
      p.getBytes("lim", &tmp, sizeof(tmp)) == sizeof(tmp) && tmp.version == kLimitsVersion &&
      tmp.typeCount == EFFECT_TYPE_COUNT) {
    g_lim = tmp;
  }
  p.end();
}

void factorySequence() {
  g_count = 0;
  for (uint8_t t = 0; t < EFFECT_TYPE_COUNT && g_count < SEQ_MAX_ENTRIES; ++t) {
    SeqEntry& e = g_entries[g_count++];
    e = SeqEntry{};
    applyTypeDefaults(e, t);
    e.uid = newUid();
  }
  g_solo = -1;
  g_bright = 100;
  g_white = 50;
}

bool readFile(const char* path, String& out) {
  File f = LittleFS.open(path, "r");
  if (!f) {
    return false;
  }
  const size_t n = f.size();
  if (n == 0 || n > SEQ_JSON_MAX_BYTES) {
    f.close();
    return false;
  }
  out.reserve(n + 1);
  out = f.readString();
  f.close();
  return out.length() == n;
}

void loadFromStorage() {
  String body;
  const char* src = nullptr;
  if (g_fsOk && LittleFS.exists(kFile) && readFile(kFile, body)) {
    src = kFile;
  } else if (g_fsOk && LittleFS.exists(kTmp) && readFile(kTmp, body)) {
    src = kTmp;  // power was cut between writing and swapping files
  }
  if (src == nullptr) {
    Serial.println(F("Sequence: no saved file, using factory sequence"));
    factorySequence();
    return;
  }
  String report;
  if (!importJson(body, true, report)) {
    Serial.printf("Sequence: saved file rejected (%s), using factory sequence\n", report.c_str());
    LittleFS.remove(kBad);
    LittleFS.rename(src, kBad);
    factorySequence();
    return;
  }
  for (uint8_t i = 0; i < g_count; ++i) {
    g_entries[i].savedPos = static_cast<int8_t>(i);
  }
  Preferences p;
  if (p.begin(kNs, true)) {
    if (p.isKey("mode")) {
      const int m = p.getChar("mode", -1);
      g_solo = (m >= 0 && m < g_count) ? m : -1;
    }
    p.end();
  }
  Serial.printf("Sequence: loaded %u entries from %s\n", g_count, src);
}

}  // namespace

void begin() {
  g_fsOk = LittleFS.begin(true);
  if (!g_fsOk) {
    Serial.println(F("Sequence: file storage unavailable — changes can't be saved"));
  }
  loadLimits();
  loadFromStorage();
  g_dirty = false;
}

void loop() {
  if (g_modePending && millis() - g_modePendingMs >= MODE_PERSIST_DELAY_MS) {
    g_modePending = false;
    int value = -1;
    if (g_solo >= 0 && g_solo < g_count) {
      value = g_entries[g_solo].savedPos;  // unsaved entries can't be found after restart
    }
    writeMode(value);
  }
}

uint8_t count() {
  return g_count;
}

SeqEntry& entry(uint8_t i) {
  return g_entries[i < SEQ_MAX_ENTRIES ? i : 0];
}

int indexOfUid(uint16_t uid) {
  for (uint8_t i = 0; i < g_count; ++i) {
    if (g_entries[i].uid == uid) {
      return i;
    }
  }
  return -1;
}

uint16_t structureRev() {
  return g_rev;
}

uint8_t globalBrightness() {
  return g_bright;
}

void setGlobalBrightness(int v) {
  g_bright = static_cast<uint8_t>(constrain(v, 0, 100));
  g_dirty = true;
}

uint8_t whitePercent() {
  return g_white;
}

void setWhitePercent(int v) {
  g_white = static_cast<uint8_t>(constrain(v, 0, 100));
  g_dirty = true;
}

int soloIndex() {
  return g_solo;
}

void setSolo(int index) {
  g_solo = (index >= 0 && index < g_count) ? index : -1;
}

bool isPlayable(int index) {
  if (index < 0 || index >= g_count) {
    return false;
  }
  if (g_solo >= 0) {
    return index == g_solo;
  }
  return !g_entries[index].disabled;
}

int playableCount() {
  int n = 0;
  for (uint8_t i = 0; i < g_count; ++i) {
    if (isPlayable(i)) {
      ++n;
    }
  }
  return n;
}

void applyTypeDefaults(SeqEntry& e, uint8_t type) {
  const EffectMeta& m = effectMeta(type);
  e.type = type < EFFECT_TYPE_COUNT ? type : 0;
  e.durationSec = m.defDurationSec;
  e.brightness = m.defBrightness;
  for (uint8_t p = 0; p < EFFECT_PARAM_COUNT; ++p) {
    e.p[p] = p < m.paramCount ? m.params[p].def : 0.0f;
  }
}

float clampParam(uint8_t type, uint8_t p, float v) {
  const EffectMeta& m = effectMeta(type);
  if (p >= m.paramCount || isnan(v)) {
    return p < m.paramCount ? m.params[p].def : 0.0f;
  }
  return clampf(v, m.params[p].minV, m.params[p].maxV);
}

int add(uint8_t type, int afterIndex) {
  if (g_count >= SEQ_MAX_ENTRIES || type >= EFFECT_TYPE_COUNT) {
    return -1;
  }
  const int pos = constrain(afterIndex + 1, 0, static_cast<int>(g_count));
  for (int i = g_count; i > pos; --i) {
    g_entries[i] = g_entries[i - 1];
  }
  SeqEntry& e = g_entries[pos];
  e = SeqEntry{};
  applyTypeDefaults(e, type);
  e.uid = newUid();
  ++g_count;
  if (g_solo >= pos) {
    ++g_solo;
  }
  bumpStructure();
  return pos;
}

bool remove(int index) {
  if (index < 0 || index >= g_count) {
    return false;
  }
  for (int i = index; i < g_count - 1; ++i) {
    g_entries[i] = g_entries[i + 1];
  }
  --g_count;
  if (g_solo == index) {
    g_solo = -1;
  } else if (g_solo > index) {
    --g_solo;
  }
  bumpStructure();
  return true;
}

bool move(int from, int to) {
  if (from < 0 || from >= g_count || to < 0 || to >= g_count || from == to) {
    return false;
  }
  const SeqEntry moving = g_entries[from];
  if (from < to) {
    for (int i = from; i < to; ++i) {
      g_entries[i] = g_entries[i + 1];
    }
  } else {
    for (int i = from; i > to; --i) {
      g_entries[i] = g_entries[i - 1];
    }
  }
  g_entries[to] = moving;
  if (g_solo == from) {
    g_solo = to;
  } else if (from < g_solo && g_solo <= to) {
    --g_solo;
  } else if (to <= g_solo && g_solo < from) {
    ++g_solo;
  }
  bumpStructure();
  return true;
}

int duplicate(int index) {
  if (index < 0 || index >= g_count || g_count >= SEQ_MAX_ENTRIES) {
    return -1;
  }
  const SeqEntry copy = g_entries[index];
  const int pos = index + 1;
  for (int i = g_count; i > pos; --i) {
    g_entries[i] = g_entries[i - 1];
  }
  g_entries[pos] = copy;
  g_entries[pos].uid = newUid();
  g_entries[pos].savedPos = -1;
  ++g_count;
  if (g_solo >= pos) {
    ++g_solo;
  }
  bumpStructure();
  return pos;
}

bool changeType(int index, uint8_t type) {
  if (index < 0 || index >= g_count || type >= EFFECT_TYPE_COUNT) {
    return false;
  }
  SeqEntry& e = g_entries[index];
  if (e.type == type) {
    return true;
  }
  // Keep the entry's name, Disable, duration and brightness; effect settings restart.
  const uint16_t dur = e.durationSec;
  const uint8_t br = e.brightness;
  applyTypeDefaults(e, type);
  e.durationSec = dur;
  e.brightness = br;
  bumpStructure();
  return true;
}

void resetToFactory() {
  factorySequence();
  for (uint8_t i = 0; i < g_count; ++i) {
    g_entries[i].savedPos = -1;
  }
  bumpStructure();
}

void markDirty() {
  g_dirty = true;
}

bool dirty() {
  return g_dirty;
}

bool save(String& err) {
  if (!g_fsOk) {
    err = "File storage is not available on this controller";
    return false;
  }
  const String json = toJson(false, true);
  File f = LittleFS.open(kTmp, "w");
  if (!f) {
    err = "Could not open the save file";
    return false;
  }
  const size_t written = f.print(json);
  f.close();
  if (written != json.length()) {
    err = "Storage full or write failed";
    LittleFS.remove(kTmp);
    return false;
  }
  if (!LittleFS.rename(kTmp, kFile)) {
    LittleFS.remove(kFile);
    if (!LittleFS.rename(kTmp, kFile)) {
      err = "Could not replace the saved file";
      return false;
    }
  }
  for (uint8_t i = 0; i < g_count; ++i) {
    g_entries[i].savedPos = static_cast<int8_t>(i);
  }
  g_modePending = false;
  writeMode(g_solo);
  g_dirty = false;
  return true;
}

void rememberModeSoon() {
  g_modePending = true;
  g_modePendingMs = millis();
}

TypeLimits& limits(uint8_t type) {
  return g_lim.types[type < EFFECT_TYPE_COUNT ? type : 0];
}

SliderRange& brightnessLimits() {
  return g_lim.brightness;
}

SliderRange& mixLimits() {
  return g_lim.mix;
}

bool saveLimits() {
  Preferences p;
  if (!p.begin(kNs, false)) {
    return false;
  }
  const size_t n = p.putBytes("lim", &g_lim, sizeof(g_lim));
  p.end();
  return n == sizeof(g_lim);
}

void resetLimits() {
  g_lim.version = kLimitsVersion;
  g_lim.typeCount = EFFECT_TYPE_COUNT;
  g_lim.brightness = {0, 100};
  g_lim.mix = {0, 100};
  for (uint8_t t = 0; t < EFFECT_TYPE_COUNT; ++t) {
    const EffectMeta& m = effectMeta(t);
    TypeLimits& l = g_lim.types[t];
    l.duration = {static_cast<float>(EFFECT_DURATION_MIN_SEC),
                  static_cast<float>(EFFECT_DURATION_MAX_SEC)};
    l.brightness = {0, 100};
    for (uint8_t p = 0; p < EFFECT_PARAM_COUNT; ++p) {
      l.p[p] = p < m.paramCount ? SliderRange{m.params[p].minV, m.params[p].maxV}
                                : SliderRange{0, 100};
    }
  }
}

String toJson(bool forUi, bool pretty) {
  JsonDocument doc;
  doc["format"] = kFormat;
  doc["version"] = kFormatVersion;
  doc["globalBrightness"] = g_bright;
  doc["whitePercent"] = g_white;
  if (g_solo >= 0) {
    doc["solo"] = g_solo + 1;
  } else {
    doc["solo"] = nullptr;
  }
  if (forUi) {
    doc["dirty"] = g_dirty;
    doc["rev"] = g_rev;
    doc["max"] = SEQ_MAX_ENTRIES;
  }
  JsonArray arr = doc["entries"].to<JsonArray>();
  char buf[24];
  for (uint8_t i = 0; i < g_count; ++i) {
    const SeqEntry& e = g_entries[i];
    const EffectMeta& m = effectMeta(e.type);
    JsonObject o = arr.add<JsonObject>();
    if (forUi) {
      o["uid"] = e.uid;
    }
    o["type"] = m.key;
    o["name"] = String(e.name);
    o["disabled"] = e.disabled;
    o["durationSec"] = e.durationSec;
    o["brightness"] = e.brightness;
    JsonObject ps = o["params"].to<JsonObject>();
    for (uint8_t p = 0; p < m.paramCount; ++p) {
      const EffectParamMeta& pm = m.params[p];
      if (pm.checkbox) {
        ps[pm.key] = e.p[p] >= 0.5f;
      } else if (pm.choiceKeys != nullptr) {
        choiceAt(pm.choiceKeys, static_cast<int>(lroundf(e.p[p])), buf, sizeof(buf));
        ps[pm.key] = String(buf);
      } else {
        ps[pm.key] = tidy(e.p[p]);
      }
    }
  }
  String out;
  out.reserve((pretty ? measureJsonPretty(doc) : measureJson(doc)) + 1);
  if (pretty) {
    serializeJsonPretty(doc, out);
  } else {
    serializeJson(doc, out);
  }
  return out;
}

bool importJson(const String& body, bool apply, String& report) {
  JsonDocument rep;
  JsonArray errs = rep["errors"].to<JsonArray>();
  JsonArray warns = rep["warnings"].to<JsonArray>();
  size_t errorCount = 0;
  auto error = [&](const String& s) {
    if (errs.size() < kMaxReportLines) {
      errs.add(s);
    }
    ++errorCount;
  };
  auto warn = [&](const String& s) {
    if (warns.size() < kMaxReportLines) {
      warns.add(s);
    }
  };
  auto finish = [&](bool applied, int n) {
    rep["ok"] = errorCount == 0;
    rep["applied"] = applied;
    rep["entries"] = n;
    rep["errorCount"] = errorCount;
    report = "";
    serializeJson(rep, report);
    return errorCount == 0;
  };

  if (body.length() > SEQ_JSON_MAX_BYTES) {
    error("The file is too big (" + String(body.length()) + " bytes; the limit is " +
          String(SEQ_JSON_MAX_BYTES) + ").");
    return finish(false, 0);
  }
  JsonDocument doc;
  const DeserializationError de = deserializeJson(doc, body);
  if (de) {
    error(String("Not valid JSON (") + de.c_str() +
          "). Check for missing commas, quotes or brackets.");
    return finish(false, 0);
  }
  if (!doc.is<JsonObject>()) {
    error("The file must be one JSON object: { \"format\": \"xmas-sequence\", ... }.");
    return finish(false, 0);
  }
  JsonObjectConst root = doc.as<JsonObjectConst>();

  if (!root["format"].isNull()) {
    const char* f = root["format"] | "";
    if (strcmp(f, kFormat) != 0) {
      error(String("\"format\" must be \"") + kFormat + "\".");
    }
  }
  if (!root["version"].isNull()) {
    if (!isNumber(root["version"])) {
      error("\"version\" must be a number (1).");
    } else if (root["version"].as<int>() > kFormatVersion) {
      error("This file is version " + String(root["version"].as<int>()) +
            "; this controller understands version " + String(kFormatVersion) + ".");
    }
  }
  static const char* const kTopKeys[] = {"format", "version", "globalBrightness", "whitePercent",
                                         "solo",   "entries", "dirty",            "rev",
                                         "max"};
  for (JsonPairConst kv : root) {
    bool known = false;
    for (const char* k : kTopKeys) {
      if (strcmp(kv.key().c_str(), k) == 0) {
        known = true;
        break;
      }
    }
    if (!known) {
      warn(String("Ignored unknown field \"") + kv.key().c_str() + "\".");
    }
  }

  auto readPercent = [&](const char* key, uint8_t fallback, const String& where) -> uint8_t {
    JsonVariantConst v = root[key];
    if (v.isNull()) {
      return fallback;
    }
    if (!isNumber(v)) {
      error(where + " must be a number from 0 to 100.");
      return fallback;
    }
    const float f = v.as<float>();
    const float c = clampf(f, 0, 100);
    if (c != f) {
      warn(where + " " + fmtNum(f) + " is outside 0–100; using " + fmtNum(c) + ".");
    }
    return static_cast<uint8_t>(lroundf(c));
  };
  const uint8_t bright = readPercent("globalBrightness", 100, "\"globalBrightness\"");
  const uint8_t white = readPercent("whitePercent", 50, "\"whitePercent\"");

  int n = 0;
  JsonVariantConst ev = root["entries"];
  if (!ev.is<JsonArrayConst>()) {
    error("\"entries\" is missing or is not a list [ ... ] of effects.");
    return finish(false, 0);
  }
  JsonArrayConst entries = ev.as<JsonArrayConst>();
  n = static_cast<int>(entries.size());
  if (n > SEQ_MAX_ENTRIES) {
    error("Too many entries: " + String(n) + " (the limit is " + String(SEQ_MAX_ENTRIES) + ").");
    return finish(false, n);
  }

  static const char* const kEntryKeys[] = {"type",       "name",       "disabled", "durationSec",
                                           "brightness", "params",     "uid"};
  int i = 0;
  for (JsonVariantConst v : entries) {
    String where = "Entry " + String(i + 1);
    SeqEntry& e = g_scratch[i];
    e = SeqEntry{};
    ++i;
    if (!v.is<JsonObjectConst>()) {
      error(where + " must be an object { \"type\": ..., ... }.");
      continue;
    }
    JsonObjectConst o = v.as<JsonObjectConst>();
    const char* typeName = o["type"].is<const char*>() ? o["type"].as<const char*>() : nullptr;
    const int type = effectTypeFromName(typeName);
    if (type < 0) {
      error(where + ": " +
            (typeName ? String("unknown type \"") + typeName + "\"" : String("\"type\" is missing")) +
            ". Valid types: " + typeList() + ".");
      continue;
    }
    const EffectMeta& m = effectMeta(static_cast<uint8_t>(type));
    where += String(" (") + m.key + ")";
    applyTypeDefaults(e, static_cast<uint8_t>(type));

    for (JsonPairConst kv : o) {
      bool known = false;
      for (const char* k : kEntryKeys) {
        if (strcmp(kv.key().c_str(), k) == 0) {
          known = true;
          break;
        }
      }
      if (!known) {
        warn(where + ": ignored unknown field \"" + kv.key().c_str() + "\".");
      }
    }

    JsonVariantConst nv = o["name"];
    if (nv.is<const char*>()) {
      const char* s = nv.as<const char*>();
      strncpy(e.name, s, SEQ_NAME_MAX);
      e.name[SEQ_NAME_MAX] = '\0';
      if (strlen(s) > SEQ_NAME_MAX) {
        warn(where + ": name shortened to " + String(SEQ_NAME_MAX) + " characters.");
      }
    } else if (!nv.isNull()) {
      error(where + ": \"name\" must be text in quotes.");
    }

    JsonVariantConst dv = o["disabled"];
    if (dv.is<bool>()) {
      e.disabled = dv.as<bool>();
    } else if (isNumber(dv) && (dv.as<int>() == 0 || dv.as<int>() == 1)) {
      e.disabled = dv.as<int>() == 1;
    } else if (!dv.isNull()) {
      error(where + ": \"disabled\" must be true or false.");
    }

    JsonVariantConst durv = o["durationSec"];
    if (isNumber(durv)) {
      const float f = durv.as<float>();
      const float c = clampf(f, EFFECT_DURATION_MIN_SEC, EFFECT_DURATION_MAX_SEC);
      if (c != f) {
        warn(where + ": durationSec " + fmtNum(f) + " is outside " +
             String(EFFECT_DURATION_MIN_SEC) + "–" + String(EFFECT_DURATION_MAX_SEC) +
             "; using " + fmtNum(c) + ".");
      }
      e.durationSec = static_cast<uint16_t>(lroundf(c));
    } else if (!durv.isNull()) {
      error(where + ": \"durationSec\" must be a number of seconds.");
    }

    JsonVariantConst bv = o["brightness"];
    if (isNumber(bv)) {
      const float f = bv.as<float>();
      const float c = clampf(f, 0, 100);
      if (c != f) {
        warn(where + ": brightness " + fmtNum(f) + " is outside 0–100; using " + fmtNum(c) + ".");
      }
      e.brightness = static_cast<uint8_t>(lroundf(c));
    } else if (!bv.isNull()) {
      error(where + ": \"brightness\" must be a number from 0 to 100.");
    }

    JsonVariantConst pv = o["params"];
    if (!pv.isNull() && !pv.is<JsonObjectConst>()) {
      error(where + ": \"params\" must be an object { \"name\": value, ... }.");
      continue;
    }
    if (pv.isNull()) {
      continue;
    }
    for (JsonPairConst kv : pv.as<JsonObjectConst>()) {
      const char* key = kv.key().c_str();
      const int p = effectParamIndex(static_cast<uint8_t>(type), key);
      if (p < 0) {
        error(where + ": unknown setting \"" + key + "\". Valid settings: " +
              paramList(static_cast<uint8_t>(type)) + ".");
        continue;
      }
      const EffectParamMeta& pm = m.params[p];
      JsonVariantConst val = kv.value();
      if (pm.checkbox) {
        if (val.is<bool>()) {
          e.p[p] = val.as<bool>() ? 1.0f : 0.0f;
        } else if (isNumber(val) && (val.as<int>() == 0 || val.as<int>() == 1)) {
          e.p[p] = static_cast<float>(val.as<int>());
        } else {
          error(where + ": \"" + pm.key + "\" must be true or false.");
        }
      } else if (pm.choiceKeys != nullptr) {
        int idx = -1;
        if (val.is<const char*>()) {
          idx = choiceIndex(pm.choiceKeys, val.as<const char*>());
          if (idx < 0) {
            idx = choiceIndex(pm.choices, val.as<const char*>());
          }
        } else if (isNumber(val)) {
          idx = val.as<int>();
          if (idx < static_cast<int>(pm.minV) || idx > static_cast<int>(pm.maxV)) {
            idx = -1;
          }
        }
        if (idx < 0) {
          error(where + ": \"" + pm.key + "\" must be one of: " + choiceList(pm.choiceKeys) + ".");
        } else {
          e.p[p] = static_cast<float>(idx);
        }
      } else if (isNumber(val)) {
        const float f = val.as<float>();
        const float c = clampf(f, pm.minV, pm.maxV);
        if (c != f) {
          warn(where + ": " + pm.key + " " + fmtNum(f) + " is outside " + fmtNum(pm.minV) + "–" +
               fmtNum(pm.maxV) + "; using " + fmtNum(c) + ".");
        }
        e.p[p] = c;
      } else {
        error(where + ": \"" + pm.key + "\" must be a number (" + fmtNum(pm.minV) + "–" +
              fmtNum(pm.maxV) + (pm.unit[0] ? String(" ") + pm.unit : String()) + ").");
      }
    }
  }

  int solo = -1;
  JsonVariantConst sv = root["solo"];
  if (!sv.isNull()) {
    if (isNumber(sv) && sv.as<int>() >= 1 && sv.as<int>() <= n &&
        sv.as<float>() == static_cast<float>(sv.as<int>())) {
      solo = sv.as<int>() - 1;
    } else {
      error("\"solo\" must be null (play the whole sequence) or an entry number from 1 to " +
            String(n) + ".");
    }
  }

  bool applied = false;
  if (errorCount == 0 && apply) {
    for (int k = 0; k < n; ++k) {
      g_entries[k] = g_scratch[k];
      g_entries[k].savedPos = -1;
      g_entries[k].uid = 0;
    }
    g_count = static_cast<uint8_t>(n);
    for (int k = 0; k < n; ++k) {
      g_entries[k].uid = newUid();
    }
    g_solo = solo;
    g_bright = bright;
    g_white = white;
    bumpStructure();
    applied = true;
  }
  return finish(applied, n);
}

}  // namespace Sequence
