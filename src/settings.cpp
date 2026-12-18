#include "settings.h"

#include <Preferences.h>

#include "effect_meta.h"

namespace Settings {

namespace {

Preferences g_prefs;
WifiSettings g_wifi;
ShowSettings g_show;

void copyField(char* dst, size_t dstLen, const String& src) {
  strncpy(dst, src.c_str(), dstLen - 1);
  dst[dstLen - 1] = '\0';
}

uint16_t clampDuration(uint16_t sec) {
  if (sec < EFFECT_DURATION_MIN_SEC) {
    return EFFECT_DURATION_MIN_SEC;
  }
  if (sec > EFFECT_DURATION_MAX_SEC) {
    return EFFECT_DURATION_MAX_SEC;
  }
  return sec;
}

void applyMetaRanges(uint8_t i) {
  const EffectMeta& m = effectMeta(i);
  EffectRanges& r = g_show.ranges[i];
  r.duration = {1, 600};
  r.localIntensity = {0, 100};
  for (uint8_t p = 0; p < EFFECT_PARAM_COUNT; ++p) {
    effectParamRange(r, p) = p < m.paramCount
                                 ? SliderRange{m.params[p].minV, m.params[p].maxV}
                                 : SliderRange{0, 100};
  }
}

// Bump when an existing p-slot changes meaning so stale saved values are ignored.
constexpr uint8_t kShowSchema = 2;

// Slots that were unused (or meant something else) before schema 2; saved values
// and slider limits for these are ignored once so the new defaults apply.
bool slotNewInSchema2(uint8_t effect, uint8_t p) {
  switch (effect) {
    case 1:  // Fading: p3 = fade out between cycles
      return p >= 3;
    case 4:  // Twinkle: p1 now means "stays lit", p3/p4 = fade down
      return p == 1 || p >= 3;
    case 6:  // Cascade: p2 = fade mode, p3 = fade length
      return p >= 2;
    case 7:  // Heartbeat: p3/p4 = last-thump fade
      return p >= 3;
    default:  // Party strobe p4 = blink length; p4/p5 never saved before
      return p >= 4;
  }
}

}  // namespace

void resetRangeDefaults() {
  g_show.globalBrightnessRange = {0, 100};
  for (uint8_t i = 0; i < EFFECT_COUNT; ++i) {
    applyMetaRanges(i);
  }
}

void resetShowDefaults() {
  g_show.globalBrightness = 70;
  g_show.maxDutyPercent = DEFAULT_MAX_DUTY_PERCENT;
  g_show.whitePercent = 50;
  g_show.swapColors = false;
  g_show.whitePercentRange = {0, 100};
  resetRangeDefaults();

  // disabled, solo, duration, localIntensity, p0..p5
  g_show.effects[0] = {false, false, 20, 100, 0, 0, 0, 0, 0, 0};  // Steady: mix is global whitePercent
  g_show.effects[1] = {false, false, 25, 100, 4, 0, 0, 1, 0, 0};  // Fading, fade out between cycles on
  g_show.effects[2] = {false, false, 15, 100, 400, 400, 0, 0, 0, 0};
  g_show.effects[3] = {false, false, 20, 100, 5, 10, 100, 0, 0, 0};
  g_show.effects[4] = {false, false, 18, 100, 180, 60, 55, 1, 200, 0};  // Twinkle
  g_show.effects[5] = {false, false, 12, 100, 3, 8, 200, 0, 60, 0};     // Party strobe
  g_show.effects[6] = {false, false, 16, 100, 250, 500, 0, 100, 0, 0};  // Cascade
  g_show.effects[7] = {false, false, 18, 100, 120, 100, 700, 0, 300, 0};  // Heartbeat
  g_show.effects[8] = {false, false, 22, 100, 0.25f, 55, 15, 0, 0, 0};  // Wave sweep
  g_show.effects[9] = {false, false, 20, 100, 25, 150, 1200, 0, 0, 0};

  for (uint8_t i = 0; i < EFFECT_COUNT; ++i) {
    g_show.effects[i].durationSec = clampDuration(g_show.effects[i].durationSec);
  }
}

void begin() {
  loadWifi();
  loadShow();
}

WifiSettings& wifi() {
  return g_wifi;
}

const WifiSettings& wifiConst() {
  return g_wifi;
}

ShowSettings& show() {
  return g_show;
}

const ShowSettings& showConst() {
  return g_show;
}

bool anySolo() {
  return soloIndex() >= 0;
}

int soloIndex() {
  for (uint8_t i = 0; i < EFFECT_COUNT; ++i) {
    if (g_show.effects[i].solo) {
      return static_cast<int>(i);
    }
  }
  return -1;
}

bool isAudible(uint8_t index) {
  if (index >= EFFECT_COUNT) {
    return false;
  }
  const EffectSettings& e = g_show.effects[index];
  if (anySolo()) {
    return e.solo;
  }
  return !e.disabled;
}

int audibleCount() {
  int n = 0;
  for (uint8_t i = 0; i < EFFECT_COUNT; ++i) {
    if (isAudible(i)) {
      ++n;
    }
  }
  return n;
}

void setSolo(uint8_t index) {
  for (uint8_t i = 0; i < EFFECT_COUNT; ++i) {
    g_show.effects[i].solo = (i == index);
  }
}

void clearSolo() {
  for (uint8_t i = 0; i < EFFECT_COUNT; ++i) {
    g_show.effects[i].solo = false;
  }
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

void loadShow() {
  resetShowDefaults();
  if (!g_prefs.begin("xmasshow", true)) {
    return;
  }
  g_show.globalBrightness =
      static_cast<uint8_t>(constrain(g_prefs.getUChar("bright", 70), 0, 100));
  g_show.maxDutyPercent = static_cast<uint8_t>(constrain(
      g_prefs.getUChar("maxDuty", DEFAULT_MAX_DUTY_PERCENT),
      MAX_DUTY_PERCENT_MIN,
      MAX_DUTY_PERCENT_MAX));
  g_show.swapColors = g_prefs.getBool("swapCol", false);
  g_show.globalBrightnessRange.minV = g_prefs.getFloat("brMin", 0);
  g_show.globalBrightnessRange.maxV = g_prefs.getFloat("brMax", 100);
  g_show.whitePercentRange.minV = g_prefs.getFloat("wMn", 0);
  g_show.whitePercentRange.maxV = g_prefs.getFloat("wMx", 100);

  const uint8_t schema = g_prefs.getUChar("schema", 1);

  for (uint8_t i = 0; i < EFFECT_COUNT; ++i) {
    char disKey[12], muteKey[12], soloKey[12], enKey[12], dKey[12], liKey[12];
    snprintf(disKey, sizeof(disKey), "e%uds", i);
    snprintf(muteKey, sizeof(muteKey), "e%umu", i);
    snprintf(soloKey, sizeof(soloKey), "e%uso", i);
    snprintf(enKey, sizeof(enKey), "e%uen", i);
    snprintf(dKey, sizeof(dKey), "e%ud", i);
    snprintf(liKey, sizeof(liKey), "e%uli", i);

    EffectSettings& e = g_show.effects[i];
    if (g_prefs.isKey(disKey)) {
      e.disabled = g_prefs.getBool(disKey, false);
    } else if (g_prefs.isKey(muteKey)) {
      e.disabled = g_prefs.getBool(muteKey, false);
    } else if (g_prefs.isKey(enKey)) {
      e.disabled = !g_prefs.getBool(enKey, true);
    }
    e.solo = g_prefs.getBool(soloKey, false);
    e.durationSec = clampDuration(g_prefs.getUShort(dKey, e.durationSec));
    e.localIntensity =
        static_cast<uint8_t>(constrain(g_prefs.getUChar(liKey, 100), 0, 100));
    EffectRanges& r = g_show.ranges[i];
    char k[16];
    snprintf(k, sizeof(k), "e%udMn", i);
    r.duration.minV = g_prefs.getFloat(k, r.duration.minV);
    snprintf(k, sizeof(k), "e%udMx", i);
    r.duration.maxV = g_prefs.getFloat(k, r.duration.maxV);
    snprintf(k, sizeof(k), "e%uliMn", i);
    r.localIntensity.minV = g_prefs.getFloat(k, r.localIntensity.minV);
    snprintf(k, sizeof(k), "e%uliMx", i);
    r.localIntensity.maxV = g_prefs.getFloat(k, r.localIntensity.maxV);

    for (uint8_t p = 0; p < EFFECT_PARAM_COUNT; ++p) {
      if (schema < kShowSchema && slotNewInSchema2(i, p)) {
        continue;
      }
      snprintf(k, sizeof(k), "e%up%u", i, p);
      float& v = effectParam(e, p);
      v = g_prefs.getFloat(k, v);
      SliderRange& pr = effectParamRange(r, p);
      snprintf(k, sizeof(k), "e%up%uMn", i, p);
      pr.minV = g_prefs.getFloat(k, pr.minV);
      snprintf(k, sizeof(k), "e%up%uMx", i, p);
      pr.maxV = g_prefs.getFloat(k, pr.maxV);
    }
  }

  // Migrate old Steady glow p0 balance → global whitePercent when unset.
  if (g_prefs.isKey("whitePct")) {
    g_show.whitePercent = static_cast<uint8_t>(
        constrain(g_prefs.getUChar("whitePct", 50), 0, 100));
  } else {
    const float legacy = g_show.effects[0].p0;
    if (legacy > 0.0f && legacy <= 100.0f) {
      g_show.whitePercent =
          static_cast<uint8_t>(constrain(lroundf(legacy), 0, 100));
    }
  }

  const int s = soloIndex();
  if (s >= 0) {
    setSolo(static_cast<uint8_t>(s));
  }
  g_prefs.end();
}

bool saveShow() {
  if (!g_prefs.begin("xmasshow", false)) {
    return false;
  }
  g_prefs.putUChar("bright", g_show.globalBrightness);
  g_prefs.putUChar("maxDuty", g_show.maxDutyPercent);
  g_prefs.putUChar("whitePct", g_show.whitePercent);
  g_prefs.putBool("swapCol", g_show.swapColors);
  g_prefs.putFloat("brMin", g_show.globalBrightnessRange.minV);
  g_prefs.putFloat("brMax", g_show.globalBrightnessRange.maxV);
  g_prefs.putFloat("wMn", g_show.whitePercentRange.minV);
  g_prefs.putFloat("wMx", g_show.whitePercentRange.maxV);

  for (uint8_t i = 0; i < EFFECT_COUNT; ++i) {
    EffectSettings& e = g_show.effects[i];
    e.durationSec = clampDuration(e.durationSec);
    char disKey[12], soloKey[12], dKey[12], liKey[12];
    snprintf(disKey, sizeof(disKey), "e%uds", i);
    snprintf(soloKey, sizeof(soloKey), "e%uso", i);
    snprintf(dKey, sizeof(dKey), "e%ud", i);
    snprintf(liKey, sizeof(liKey), "e%uli", i);
    g_prefs.putBool(disKey, e.disabled);
    g_prefs.putBool(soloKey, e.solo);
    g_prefs.putUShort(dKey, e.durationSec);
    g_prefs.putUChar(liKey, e.localIntensity);

    const EffectRanges& r = g_show.ranges[i];
    char k[16];
    snprintf(k, sizeof(k), "e%udMn", i);
    g_prefs.putFloat(k, r.duration.minV);
    snprintf(k, sizeof(k), "e%udMx", i);
    g_prefs.putFloat(k, r.duration.maxV);
    snprintf(k, sizeof(k), "e%uliMn", i);
    g_prefs.putFloat(k, r.localIntensity.minV);
    snprintf(k, sizeof(k), "e%uliMx", i);
    g_prefs.putFloat(k, r.localIntensity.maxV);

    const uint8_t used = effectMeta(i).paramCount;
    for (uint8_t p = 0; p < used; ++p) {
      snprintf(k, sizeof(k), "e%up%u", i, p);
      g_prefs.putFloat(k, effectParam(e, p));
      const SliderRange& pr = effectParamRange(r, p);
      snprintf(k, sizeof(k), "e%up%uMn", i, p);
      g_prefs.putFloat(k, pr.minV);
      snprintf(k, sizeof(k), "e%up%uMx", i, p);
      g_prefs.putFloat(k, pr.maxV);
    }
  }
  g_prefs.putUChar("schema", kShowSchema);
  g_prefs.end();
  return true;
}

}  // namespace Settings
