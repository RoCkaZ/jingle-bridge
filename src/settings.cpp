#include "settings.h"

#include <Preferences.h>
#include <math.h>
#include <nvs.h>
#include <stdio.h>

namespace Settings {

namespace {

Preferences g_prefs;
WifiSettings g_wifi;
HardwareSettings g_hw;
char g_wifiSaveError[160] = "";

void setWifiSaveError(const char* text) {
  strncpy(g_wifiSaveError, text, sizeof(g_wifiSaveError) - 1);
  g_wifiSaveError[sizeof(g_wifiSaveError) - 1] = '\0';
}

size_t nvsAvailableEntries() {
  nvs_stats_t stats{};
  if (nvs_get_stats(nullptr, &stats) != ESP_OK) {
    return 0;
  }
  return stats.available_entries;
}

// Old firmware left a crash-log namespace behind. Clear it if storage is tight.
void freeOldCrashLogSpace() {
  if (nvsAvailableEntries() >= 32) {
    return;
  }
  Preferences old;
  if (!old.begin("xmascrash", false)) {
    return;
  }
  old.clear();
  old.end();
}

void copyField(char* dst, size_t dstLen, const String& src) {
  strncpy(dst, src.c_str(), dstLen - 1);
  dst[dstLen - 1] = '\0';
}

float clampGamma(float v) {
  if (isnan(v) || v < BRIGHTNESS_GAMMA_MIN) {
    return BRIGHTNESS_GAMMA_MIN;
  }
  if (v > BRIGHTNESS_GAMMA_MAX) {
    return BRIGHTNESS_GAMMA_MAX;
  }
  return v;
}

bool sameText(const char* a, const char* b) {
  return strcmp(a, b) == 0;
}

// Same keys as firmware 1.x, so flashing an older version keeps these.
void loadHardware() {
  g_hw = HardwareSettings{};
  if (!g_prefs.begin("xmasshow", true)) {
    return;
  }
  g_hw.maxDutyPercent = static_cast<uint8_t>(constrain(
      g_prefs.getUChar("maxDuty", DEFAULT_MAX_DUTY_PERCENT),
      MAX_DUTY_PERCENT_MIN,
      MAX_DUTY_PERCENT_MAX));
  g_hw.swapColors = g_prefs.getBool("swapCol", false);
  g_hw.brightnessGamma = clampGamma(g_prefs.getFloat("gamma", DEFAULT_BRIGHTNESS_GAMMA));
  g_prefs.end();
}

bool readWifi(WifiSettings& out) {
  out = WifiSettings{};
  if (!g_prefs.begin("xmaswifi", true)) {
    return false;
  }
  out.staEnabled = g_prefs.getBool("ena", false);
  out.useDhcp = g_prefs.getBool("dhcp", true);
  copyField(out.ssid, sizeof(out.ssid), g_prefs.getString("ssid", ""));
  copyField(out.password, sizeof(out.password), g_prefs.getString("pass", ""));
  copyField(out.ip, sizeof(out.ip), g_prefs.getString("ip", "192.168.1.50"));
  copyField(out.gateway, sizeof(out.gateway), g_prefs.getString("gw", "192.168.1.1"));
  copyField(out.subnet, sizeof(out.subnet), g_prefs.getString("mask", "255.255.255.0"));
  copyField(out.dns, sizeof(out.dns), g_prefs.getString("dns", "192.168.1.1"));
  g_prefs.end();
  return true;
}

bool wifiMatches(const WifiSettings& a, const WifiSettings& b) {
  return a.staEnabled == b.staEnabled && a.useDhcp == b.useDhcp &&
         sameText(a.ssid, b.ssid) && sameText(a.password, b.password) &&
         sameText(a.ip, b.ip) && sameText(a.gateway, b.gateway) &&
         sameText(a.subnet, b.subnet) && sameText(a.dns, b.dns);
}

}  // namespace

void begin() {
  freeOldCrashLogSpace();
  loadWifi();
  loadHardware();
}

const char* wifiSaveError() {
  return g_wifiSaveError;
}

WifiSettings& wifi() {
  return g_wifi;
}

const WifiSettings& wifiConst() {
  return g_wifi;
}

HardwareSettings& hardware() {
  return g_hw;
}

const HardwareSettings& hardwareConst() {
  return g_hw;
}

bool saveHardware() {
  g_hw.brightnessGamma = clampGamma(g_hw.brightnessGamma);
  if (!g_prefs.begin("xmasshow", false)) {
    return false;
  }
  const bool ok = g_prefs.putUChar("maxDuty", g_hw.maxDutyPercent) > 0 &&
                  g_prefs.putBool("swapCol", g_hw.swapColors) > 0 &&
                  g_prefs.putFloat("gamma", g_hw.brightnessGamma) > 0;
  g_prefs.end();
  if (!ok) {
    return false;
  }
  HardwareSettings check{};
  if (!g_prefs.begin("xmasshow", true)) {
    return false;
  }
  check.maxDutyPercent = g_prefs.getUChar("maxDuty", 0);
  check.swapColors = g_prefs.getBool("swapCol", false);
  check.brightnessGamma = g_prefs.getFloat("gamma", 0);
  g_prefs.end();
  return check.maxDutyPercent == g_hw.maxDutyPercent &&
         check.swapColors == g_hw.swapColors &&
         fabsf(check.brightnessGamma - g_hw.brightnessGamma) < 0.001f;
}

void loadWifi() {
  if (!readWifi(g_wifi)) {
    g_wifi = WifiSettings{};
  }
}

bool writeAndCheckText(const char* key, const char* want, const char* label) {
  g_prefs.putString(key, want);
  // A missing or unreadable key returns this sentinel, which cannot be a real value.
  const String got = g_prefs.getString(key, String('\x01'));
  if (got != want) {
    char msg[128];
    snprintf(msg, sizeof(msg), "Could not store the %s", label);
    setWifiSaveError(msg);
    return false;
  }
  return true;
}

bool writeAndCheckFlag(const char* key, bool want, const char* label) {
  if (g_prefs.putBool(key, want) == 0 || g_prefs.getBool(key, !want) != want) {
    char msg[128];
    snprintf(msg, sizeof(msg), "Could not store the %s", label);
    setWifiSaveError(msg);
    return false;
  }
  return true;
}

bool saveWifiOnce(const WifiSettings& want) {
  if (!g_prefs.begin("xmaswifi", false)) {
    setWifiSaveError("Could not open saved network storage");
    return false;
  }
  const bool ok = writeAndCheckFlag("ena", want.staEnabled, "connect setting") &&
                  writeAndCheckFlag("dhcp", want.useDhcp, "address setting") &&
                  writeAndCheckText("ssid", want.ssid, "network name") &&
                  writeAndCheckText("pass", want.password, "network password") &&
                  writeAndCheckText("ip", want.ip, "fixed IP") &&
                  writeAndCheckText("gw", want.gateway, "gateway") &&
                  writeAndCheckText("mask", want.subnet, "subnet") &&
                  writeAndCheckText("dns", want.dns, "DNS");
  g_prefs.end();
  return ok;
}

bool saveWifi() {
  const WifiSettings want = g_wifi;
  g_wifiSaveError[0] = '\0';
  freeOldCrashLogSpace();
  if (!saveWifiOnce(want)) {
    // One retry after freeing the unused old crash log, in case storage was full.
    Preferences old;
    if (old.begin("xmascrash", false)) {
      old.clear();
      old.end();
    }
    if (!saveWifiOnce(want)) {
      if (g_wifiSaveError[0] == '\0') {
        setWifiSaveError("Could not save network settings");
      }
      char msg[160];
      snprintf(msg, sizeof(msg), "%.100s (free space %u)", g_wifiSaveError,
               static_cast<unsigned>(nvsAvailableEntries()));
      setWifiSaveError(msg);
      return false;
    }
  }

  WifiSettings stored;
  if (!readWifi(stored) || !wifiMatches(want, stored)) {
    setWifiSaveError("Saved network settings did not read back correctly");
    return false;
  }
  g_wifi = stored;
  return true;
}

}  // namespace Settings
