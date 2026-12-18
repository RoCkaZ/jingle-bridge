#include "crash_log.h"

#include <Preferences.h>
#include <esp_system.h>

#include "config.h"

namespace CrashLog {

namespace {

Preferences g_prefs;
Entry g_entries[kSlots] = {};
uint8_t g_count = 0;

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

bool isInteresting(esp_reset_reason_t rr) {
  // Skip power-on and intentional software reboot (OTA). Keep real faults.
  return rr == ESP_RST_PANIC || rr == ESP_RST_INT_WDT || rr == ESP_RST_TASK_WDT ||
         rr == ESP_RST_WDT || rr == ESP_RST_BROWNOUT;
}

void load() {
  g_count = 0;
  if (!g_prefs.begin("xmascrash", true)) {
    return;
  }
  g_count = static_cast<uint8_t>(constrain(g_prefs.getUChar("n", 0), 0, kSlots));
  for (uint8_t i = 0; i < g_count; ++i) {
    char rk[8], fk[8], hk[8], mk[8], tk[8];
    snprintf(rk, sizeof(rk), "r%u", i);
    snprintf(fk, sizeof(fk), "f%u", i);
    snprintf(hk, sizeof(hk), "h%u", i);
    snprintf(mk, sizeof(mk), "m%u", i);
    snprintf(tk, sizeof(tk), "t%u", i);
    String reason = g_prefs.getString(rk, "");
    String fw = g_prefs.getString(fk, "");
    strncpy(g_entries[i].reason, reason.c_str(), sizeof(g_entries[i].reason) - 1);
    strncpy(g_entries[i].fw, fw.c_str(), sizeof(g_entries[i].fw) - 1);
    g_entries[i].freeHeap = g_prefs.getUInt(hk, 0);
    g_entries[i].minFreeHeap = g_prefs.getUInt(mk, 0);
    g_entries[i].millisAtBoot = g_prefs.getUInt(tk, 0);
  }
  g_prefs.end();
}

void save() {
  if (!g_prefs.begin("xmascrash", false)) {
    return;
  }
  g_prefs.putUChar("n", g_count);
  for (uint8_t i = 0; i < g_count; ++i) {
    char rk[8], fk[8], hk[8], mk[8], tk[8];
    snprintf(rk, sizeof(rk), "r%u", i);
    snprintf(fk, sizeof(fk), "f%u", i);
    snprintf(hk, sizeof(hk), "h%u", i);
    snprintf(mk, sizeof(mk), "m%u", i);
    snprintf(tk, sizeof(tk), "t%u", i);
    g_prefs.putString(rk, g_entries[i].reason);
    g_prefs.putString(fk, g_entries[i].fw);
    g_prefs.putUInt(hk, g_entries[i].freeHeap);
    g_prefs.putUInt(mk, g_entries[i].minFreeHeap);
    g_prefs.putUInt(tk, g_entries[i].millisAtBoot);
  }
  g_prefs.end();
}

}  // namespace

void begin() {
  load();
  const esp_reset_reason_t rr = esp_reset_reason();
  if (!isInteresting(rr)) {
    return;
  }
  // Newest first — shift down.
  for (int i = static_cast<int>(kSlots) - 1; i >= 1; --i) {
    g_entries[i] = g_entries[i - 1];
  }
  Entry& e = g_entries[0];
  memset(&e, 0, sizeof(e));
  strncpy(e.reason, reasonText(rr), sizeof(e.reason) - 1);
  strncpy(e.fw, FIRMWARE_VERSION, sizeof(e.fw) - 1);
  e.freeHeap = ESP.getFreeHeap();
  e.minFreeHeap = ESP.getMinFreeHeap();
  e.millisAtBoot = millis();
  if (g_count < kSlots) {
    ++g_count;
  }
  save();
  Serial.printf("CrashLog: recorded %s (fw %s, heap %lu)\n", e.reason, e.fw,
                static_cast<unsigned long>(e.freeHeap));
}

const Entry* entries() {
  return g_entries;
}

uint8_t count() {
  return g_count;
}

String toJson() {
  String j = "[";
  for (uint8_t i = 0; i < g_count; ++i) {
    if (i) {
      j += ',';
    }
    j += "{\"reason\":\"";
    j += g_entries[i].reason;
    j += "\",\"fw\":\"";
    j += g_entries[i].fw;
    j += "\",\"freeHeap\":";
    j += String(g_entries[i].freeHeap);
    j += ",\"minFreeHeap\":";
    j += String(g_entries[i].minFreeHeap);
    j += '}';
  }
  j += ']';
  return j;
}

}  // namespace CrashLog
