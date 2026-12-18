#include <Arduino.h>

#include "bipolar_pwm.h"
#include "button.h"
#include "config.h"
#include "crash_log.h"
#include "effect.h"
#include "hbridge.h"
#include "settings.h"
#include "web_ui.h"
#include "wifi_ctrl.h"

namespace {

bool waitBootApHold() {
  const uint32_t start = millis();
  while (millis() - start < BOOT_AP_HOLD_MS) {
    if (digitalRead(PIN_BUTTON) != LOW) {
      return false;
    }
    delay(10);
  }
  return digitalRead(PIN_BUTTON) == LOW;
}

void pulseAll(uint8_t times) {
  for (uint8_t i = 0; i < times; ++i) {
    BipolarPwm::setDuties(50, 50);
    delay(BOOT_AP_PULSE_ON_MS);
    BipolarPwm::setDuties(0, 0);
    delay(BOOT_AP_PULSE_OFF_MS);
  }
}

}  // namespace

void setup() {
  Serial.begin(SERIAL_BAUD);
  delay(200);
  Serial.println();
  Serial.println(F("MantasXmasLights"));

  Settings::begin();
  CrashLog::begin();

  pinMode(PIN_BUTTON, INPUT_PULLUP);

  HBridge::begin();
  BipolarPwm::begin();
  Button::begin();

  HBridge::enable();
  delay(2);
  BipolarPwm::start();
  BipolarPwm::setDuties(0, 0);

  const bool wantAp = waitBootApHold();
  if (wantAp) {
    Serial.println(F("Boot hold captured — setup hotspot mode"));
    pulseAll(3);
    delay(BOOT_AP_PAUSE_BEFORE_SHOW_MS);
  }

  WifiCtrl::begin(wantAp);
  Effect::begin();
  WebUi::begin();

  if (wantAp) {
    Serial.println(F("Join Wi‑Fi xmas.net → http://192.168.4.1/"));
  }
  Serial.println(F("On home network try http://xmas.local/ when joined"));
}

void loop() {
  if (Button::wasLongPress()) {
    Effect::togglePause();
  }
  if (Button::wasShortPress()) {
    Effect::buttonShortPress();
  }
  Effect::loop();
  WifiCtrl::loop();
  WebUi::loop();
}
