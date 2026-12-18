#pragma once

#include <Arduino.h>

namespace WifiCtrl {

// startAp=false: home Wi‑Fi only (if configured). Soft hotspot stays off.
void begin(bool startAp);
void loop();

bool applyStation();
void disconnectStation();

void startAccessPoint();
void stopAccessPoint();
bool accessPointEnabled();
void noteHttpActivity();
// Box button: turn the setup hotspot on, or restart its switch-off timers.
void buttonActivity();

String softApIp();
String stationIp();
bool stationConnected();
int stationStatus();
int stationRssi();
int apClientCount();

}  // namespace WifiCtrl
