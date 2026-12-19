#include <Arduino.h>

#include "bipolar_pwm.h"
#include "button.h"
#include "config.h"
#include "crash_log.h"
#include "effect.h"
#include "hbridge.h"
#include "sequence.h"
#include "settings.h"
#include "web_ui.h"
#include "wifi_ctrl.h"

namespace {

uint32_t g_lastLoopMs = 0;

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

void handleButton() {
  if (Button::wasLongPress()) {
    CrashLog::noteAction("button long");
    Effect::togglePower();
  }
  if (Button::wasShortPress()) {
    CrashLog::noteAction("button short");
    Effect::nextMode();
    Sequence::rememberModeSoon();
  }
  if (Button::wasDoublePress()) {
    CrashLog::noteAction("button double");
    Effect::playWholeSequence();
    Sequence::rememberModeSoon();
  }
}

}  // namespace

void setup() {
  Serial.begin(SERIAL_BAUD);
  delay(200);
  Serial.println();
  Serial.printf("MantasXmasLights fw %s\n", FIRMWARE_VERSION);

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

  Sequence::begin();
  WifiCtrl::begin(wantAp);
  Effect::begin();
  WebUi::begin();

  // Re-read the button after the boot hold so a still-held press cannot turn
  // the lights off. Normal presses start only after the first release.
  Button::begin();
  if (digitalRead(PIN_BUTTON) == LOW) {
    Button::ignoreUntilRelease();
  }

  if (wantAp) {
    Serial.println(F("Join Wi‑Fi xmas.net → http://192.168.4.1/"));
  }
  Serial.println(F("On home network try http://xmas.local/ when joined"));
}

void loop() {
  const uint32_t now = millis();
  const uint32_t gap = g_lastLoopMs ? now - g_lastLoopMs : 0;
  g_lastLoopMs = now;
  const int playing = Effect::currentIndex();
  CrashLog::tick(playing, playing >= 0 ? Sequence::entry(playing).type : -1, Effect::isOn(), gap);

  CrashLog::setStage(CrashLog::kStageButton);
  handleButton();
  CrashLog::setStage(CrashLog::kStageEffect);
  Effect::loop();
  CrashLog::setStage(CrashLog::kStageWifi);
  WifiCtrl::loop();
  CrashLog::setStage(CrashLog::kStageWeb);
  WebUi::loop();
  CrashLog::setStage(CrashLog::kStageSequence);
  Sequence::loop();
  CrashLog::setStage(CrashLog::kStageIdle);
}
