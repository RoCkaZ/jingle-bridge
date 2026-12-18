#include "settings.h"

#include <Preferences.h>

namespace Settings {

namespace {

Preferences g_prefs;
WifiSettings g_wifi;
HardwareSettings g_hw;

void copyField(char* dst, size_t dstLen, const String& src) {
  strncpy(dst, src.c_str(), dstLen - 1);
  dst[dstLen - 1] = '\0';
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
  g_prefs.end();
}

}  // namespace

void begin() {
  loadWifi();
  loadHardware();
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
  if (!g_prefs.begin("xmasshow", false)) {
    return false;
  }
  g_prefs.putUChar("maxDuty", g_hw.maxDutyPercent);
  g_prefs.putBool("swapCol", g_hw.swapColors);
  g_prefs.end();
  return true;
}

void loadWifi() {
  g_wifi = WifiSettings{};
  if (!g_prefs.begin("xmaswifi", true)) {
    return;
  }
  g_wifi.staEnabled = g_prefs.getBool("ena", false);
  g_wifi.useDhcp = g_prefs.getBool("dhcp", true);
  copyField(g_wifi.ssid, sizeof(g_wifi.ssid), g_prefs.getString("ssid", ""));
  copyField(g_wifi.password, sizeof(g_wifi.password), g_prefs.getString("pass", ""));
  copyField(g_wifi.ip, sizeof(g_wifi.ip), g_prefs.getString("ip", "192.168.1.50"));
  copyField(g_wifi.gateway, sizeof(g_wifi.gateway),
            g_prefs.getString("gw", "192.168.1.1"));
  copyField(g_wifi.subnet, sizeof(g_wifi.subnet),
            g_prefs.getString("mask", "255.255.255.0"));
  copyField(g_wifi.dns, sizeof(g_wifi.dns), g_prefs.getString("dns", "192.168.1.1"));
  g_prefs.end();
}

bool saveWifi() {
  if (!g_prefs.begin("xmaswifi", false)) {
    return false;
  }
  g_prefs.putBool("ena", g_wifi.staEnabled);
  g_prefs.putBool("dhcp", g_wifi.useDhcp);
  g_prefs.putString("ssid", g_wifi.ssid);
  g_prefs.putString("pass", g_wifi.password);
  g_prefs.putString("ip", g_wifi.ip);
  g_prefs.putString("gw", g_wifi.gateway);
  g_prefs.putString("mask", g_wifi.subnet);
  g_prefs.putString("dns", g_wifi.dns);
  g_prefs.end();
  return true;
}

}  // namespace Settings
