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

// Wiring / safety settings. Never part of the sequence file.
struct HardwareSettings {
  uint8_t maxDutyPercent = DEFAULT_MAX_DUTY_PERCENT;
  // When true, physical outputs for white/yellow are swapped (wiring / string order).
  bool swapColors = false;
  // 1.0 = PWM follows the brightness numbers directly. Higher values make low
  // slider positions dimmer so equal slider steps look more even.
  float brightnessGamma = DEFAULT_BRIGHTNESS_GAMMA;
};

namespace Settings {

void begin();

WifiSettings& wifi();
const WifiSettings& wifiConst();
bool saveWifi();
const char* wifiSaveError();
void loadWifi();

HardwareSettings& hardware();
const HardwareSettings& hardwareConst();
bool saveHardware();

}  // namespace Settings
