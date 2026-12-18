#pragma once

#include <Arduino.h>

#include "config.h"

struct WifiSettings {
  bool staEnabled = false;
  char ssid[33] = {};
  char password[65] = {};
  bool useDhcp = true;
  char ip[16] = "192.168.1.50";
  char gateway[16] = "192.168.1.1";
  char subnet[16] = "255.255.255.0";
  char dns[16] = "192.168.1.1";
};

struct EffectSettings {
  bool disabled = false;
  bool solo = false;
  uint16_t durationSec = EFFECT_DURATION_DEFAULT_SEC;
  uint8_t localIntensity = 100;  // % of global brightness
  float p0 = 0;
  float p1 = 0;
  float p2 = 0;
  float p3 = 0;
  float p4 = 0;
  float p5 = 0;
};

// User-adjustable slider limits (persisted).
struct SliderRange {
  float minV = 0;
  float maxV = 100;
};

struct EffectRanges {
  SliderRange duration{1, 600};
  SliderRange localIntensity{0, 100};
  SliderRange p0{0, 100};
  SliderRange p1{0, 100};
  SliderRange p2{0, 100};
  SliderRange p3{0, 100};
  SliderRange p4{0, 100};
  SliderRange p5{0, 100};
};

inline float& effectParam(EffectSettings& e, uint8_t i) {
  switch (i) {
    case 0: return e.p0;
    case 1: return e.p1;
    case 2: return e.p2;
    case 3: return e.p3;
    case 4: return e.p4;
    default: return e.p5;
  }
}

inline float effectParam(const EffectSettings& e, uint8_t i) {
  return effectParam(const_cast<EffectSettings&>(e), i);
}

inline SliderRange& effectParamRange(EffectRanges& r, uint8_t i) {
  switch (i) {
    case 0: return r.p0;
    case 1: return r.p1;
    case 2: return r.p2;
    case 3: return r.p3;
    case 4: return r.p4;
    default: return r.p5;
  }
}

inline const SliderRange& effectParamRange(const EffectRanges& r, uint8_t i) {
  return effectParamRange(const_cast<EffectRanges&>(r), i);
}

struct ShowSettings {
  uint8_t globalBrightness = 70;
  uint8_t maxDutyPercent = DEFAULT_MAX_DUTY_PERCENT;  // hardware PWM ceiling
  // Logical mix: 0 = all yellow, 100 = all white, 50 = even. Applied to every effect.
  uint8_t whitePercent = 50;
  // When true, physical outputs for white/yellow are swapped (wiring / string order).
  bool swapColors = false;
  SliderRange globalBrightnessRange{0, 100};
  SliderRange whitePercentRange{0, 100};
  EffectSettings effects[EFFECT_COUNT];
  EffectRanges ranges[EFFECT_COUNT];
};

namespace Settings {

void begin();

WifiSettings& wifi();
const WifiSettings& wifiConst();
bool saveWifi();
void loadWifi();

ShowSettings& show();
const ShowSettings& showConst();
bool saveShow();
void loadShow();
void resetShowDefaults();
void resetRangeDefaults();

bool anySolo();
int soloIndex();
bool isAudible(uint8_t index);
int audibleCount();
void setSolo(uint8_t index);
void clearSolo();

}  // namespace Settings
