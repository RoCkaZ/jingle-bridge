#include "crash_log.h"

#include <Preferences.h>
#include <WiFi.h>
#include <esp_attr.h>
#include <esp_rom_sys.h>
#include <esp_system.h>
#include <time.h>

#include "config.h"
#include "effect_meta.h"

namespace CrashLog {

namespace {

constexpr char kNs[] = "xmascrash2";
constexpr uint32_t kMagic = 0x58C0FFEEu;

// Survives watchdog and software restarts (not power cuts).
struct Snapshot {
  uint32_t magic;
  uint32_t uptimeMs;
  uint32_t epoch;
  uint32_t freeHeap;
  uint32_t maxLoopGapMs;
  uint32_t actionMs;
  int8_t entryNo;
  uint8_t effectType;
  uint8_t stage;
  uint8_t wifiStatus;
  uint8_t apOn;
  uint8_t lightsOn;
  char action[28];
};
RTC_NOINIT_ATTR Snapshot s_snap;

Entry g_entries[kSlots] = {};
uint8_t g_count = 0;
uint32_t g_lastSlowMs = 0;

const char* reasonText(esp_reset_reason_t rr) {
  switch (rr) {
    case ESP_RST_POWERON:
      return "power";
    case ESP_RST_SW:
      return "software";
    case ESP_RST_PANIC:
      return "panic";
    case ESP_RST_INT_WDT:
      return "int_wdt";
    case ESP_RST_TASK_WDT:
      return "task_wdt";
    case ESP_RST_WDT:
      return "watchdog";
    case ESP_RST_BROWNOUT:
      return "brownout";
    case ESP_RST_DEEPSLEEP:
      return "deepsleep";
    case ESP_RST_SDIO:
      return "sdio";
    default:
      return "other";
  }
}

const char* hwCodeText(uint8_t c) {
  switch (c) {
    case 1:
      return "power on";
    case 3:
      return "software";
    case 5:
      return "deep sleep";
    case 7:
      return "timer watchdog 0";
    case 8:
      return "timer watchdog 1";
    case 9:
      return "RTC watchdog (core)";
    case 11:
      return "CPU timer watchdog";
    case 12:
      return "CPU software";
    case 13:
      return "CPU RTC watchdog";
    case 14:
      return "reset by other CPU";
    case 15:
      return "brownout";
    case 16:
      return "RTC watchdog (system)";
    default:
      return "other";
  }
}

const char* stageText(uint8_t s) {
  switch (s) {
    case kStageBoot:
      return "starting up";
    case kStageButton:
      return "reading button";
    case kStageEffect:
      return "drawing effect";
    case kStageWifi:
      return "Wi-Fi housekeeping";
    case kStageWeb:
      return "answering web page";
    case kStageSequence:
      return "saving mode";
    case kStageIdle:
      return "idle";
    default:
      return "?";
  }
}

bool isInteresting(esp_reset_reason_t rr) {
  // Skip power-on and intentional software reboot (OTA). Keep real faults.
  return rr == ESP_RST_PANIC || rr == ESP_RST_INT_WDT || rr == ESP_RST_TASK_WDT ||
         rr == ESP_RST_WDT || rr == ESP_RST_BROWNOUT;
}

void load() {
  g_count = 0;
  Preferences p;
  if (!p.begin(kNs, true)) {
    return;
  }
  const uint8_t n = static_cast<uint8_t>(constrain(p.getUChar("n", 0), 0, kSlots));
  for (uint8_t i = 0; i < n; ++i) {
    char k[6];
    snprintf(k, sizeof(k), "e%u", i);
    if (p.getBytesLength(k) == sizeof(Entry) &&
        p.getBytes(k, &g_entries[g_count], sizeof(Entry)) == sizeof(Entry)) {
      g_entries[g_count].reason[sizeof(g_entries[0].reason) - 1] = '\0';
      g_entries[g_count].fw[sizeof(g_entries[0].fw) - 1] = '\0';
      g_entries[g_count].lastAction[sizeof(g_entries[0].lastAction) - 1] = '\0';
      ++g_count;
    }
  }
  p.end();
}

void save() {
  Preferences p;
  if (!p.begin(kNs, false)) {
    return;
  }
  p.putUChar("n", g_count);
  for (uint8_t i = 0; i < g_count; ++i) {
    char k[6];
    snprintf(k, sizeof(k), "e%u", i);
    p.putBytes(k, &g_entries[i], sizeof(Entry));
  }
  p.end();
}

void appendEscaped(String& j, const char* s) {
  for (; *s; ++s) {
    if (*s == '"' || *s == '\\') {
      j += '\\';
    }
    if (static_cast<uint8_t>(*s) >= 0x20) {
      j += *s;
    }
  }
}

}  // namespace

void begin() {
  load();
  const esp_reset_reason_t rr = esp_reset_reason();
  const bool snapValid = s_snap.magic == kMagic;
  if (isInteresting(rr)) {
    for (int i = static_cast<int>(kSlots) - 1; i >= 1; --i) {
      g_entries[i] = g_entries[i - 1];
    }
    Entry& e = g_entries[0];
    memset(&e, 0, sizeof(e));
    strncpy(e.reason, reasonText(rr), sizeof(e.reason) - 1);
    strncpy(e.fw, FIRMWARE_VERSION, sizeof(e.fw) - 1);
    e.hwCode0 = static_cast<uint8_t>(esp_rom_get_reset_reason(0));
    e.hwCode1 = static_cast<uint8_t>(esp_rom_get_reset_reason(1));
    e.entryNo = 0;
    e.effectType = 0xFF;
    if (snapValid) {
      e.haveSnapshot = true;
      e.stage = s_snap.stage;
      e.wifiStatus = s_snap.wifiStatus;
      e.apOn = s_snap.apOn != 0;
      e.lightsOn = s_snap.lightsOn != 0;
      e.entryNo = s_snap.entryNo;
      e.effectType = s_snap.effectType;
      e.uptimeSec = s_snap.uptimeMs / 1000UL;
      e.epoch = s_snap.epoch;
      e.freeHeap = s_snap.freeHeap;
      e.maxLoopGapMs = s_snap.maxLoopGapMs;
      e.actionAgoMs = s_snap.actionMs ? s_snap.uptimeMs - s_snap.actionMs : 0;
      memcpy(e.lastAction, s_snap.action, sizeof(e.lastAction));
      e.lastAction[sizeof(e.lastAction) - 1] = '\0';
    }
    e.minFreeHeap = ESP.getMinFreeHeap();
    if (g_count < kSlots) {
      ++g_count;
    }
    save();
    Serial.printf("CrashLog: recorded %s (hw %u/%u, stage %s, last \"%s\")\n", e.reason,
                  e.hwCode0, e.hwCode1, stageText(e.stage), e.lastAction);
  }
  memset(&s_snap, 0, sizeof(s_snap));
  s_snap.magic = kMagic;
  s_snap.entryNo = 0;
  s_snap.effectType = 0xFF;
}

void setStage(uint8_t stage) {
  s_snap.stage = stage;
}

void noteAction(const char* what) {
  strncpy(s_snap.action, what, sizeof(s_snap.action) - 1);
  s_snap.action[sizeof(s_snap.action) - 1] = '\0';
  s_snap.actionMs = millis();
}

void tick(int entryIndex, int effectType, bool lightsOn, uint32_t loopGapMs) {
  const uint32_t now = millis();
  s_snap.uptimeMs = now;
  s_snap.entryNo = static_cast<int8_t>(entryIndex >= 0 ? entryIndex + 1 : 0);
  s_snap.effectType = effectType >= 0 ? static_cast<uint8_t>(effectType) : 0xFF;
  s_snap.lightsOn = lightsOn ? 1 : 0;
  if (loopGapMs > s_snap.maxLoopGapMs) {
    s_snap.maxLoopGapMs = loopGapMs;
  }
  if (now - g_lastSlowMs >= 1000) {
    g_lastSlowMs = now;
    const time_t t = time(nullptr);
    s_snap.epoch = t > 1700000000 ? static_cast<uint32_t>(t) : 0;
    s_snap.freeHeap = ESP.getFreeHeap();
    s_snap.wifiStatus = static_cast<uint8_t>(WiFi.status());
    s_snap.apOn = (WiFi.getMode() & WIFI_AP) ? 1 : 0;
  }
}

void clear() {
  g_count = 0;
  memset(g_entries, 0, sizeof(g_entries));
  save();
}

String toJson() {
  String j = "[";
  for (uint8_t i = 0; i < g_count; ++i) {
    const Entry& e = g_entries[i];
    if (i) {
      j += ',';
    }
    j += "{\"reason\":\"";
    j += e.reason;
    j += "\",\"fw\":\"";
    appendEscaped(j, e.fw);
    j += "\",\"hw\":\"";
    j += String(e.hwCode0);
    j += ' ';
    j += hwCodeText(e.hwCode0);
    j += " / ";
    j += String(e.hwCode1);
    j += ' ';
    j += hwCodeText(e.hwCode1);
    j += "\",\"minFreeHeap\":";
    j += String(e.minFreeHeap);
    j += ",\"snapshot\":";
    j += e.haveSnapshot ? "true" : "false";
    if (e.haveSnapshot) {
      j += ",\"stage\":\"";
      j += stageText(e.stage);
      j += "\",\"uptimeSec\":";
      j += String(e.uptimeSec);
      j += ",\"epoch\":";
      j += String(e.epoch);
      j += ",\"entryNo\":";
      j += String(e.entryNo);
      j += ",\"effect\":\"";
      j += e.effectType < EFFECT_TYPE_COUNT ? effectMeta(e.effectType).name : "none";
      j += "\",\"lightsOn\":";
      j += e.lightsOn ? "true" : "false";
      j += ",\"wifiStatus\":";
      j += String(e.wifiStatus);
      j += ",\"hotspotOn\":";
      j += e.apOn ? "true" : "false";
      j += ",\"freeHeap\":";
      j += String(e.freeHeap);
      j += ",\"maxLoopGapMs\":";
      j += String(e.maxLoopGapMs);
      j += ",\"lastAction\":\"";
      appendEscaped(j, e.lastAction);
      j += "\",\"lastActionAgoMs\":";
      j += String(e.actionAgoMs);
    }
    j += '}';
  }
  j += ']';
  return j;
}

}  // namespace CrashLog
