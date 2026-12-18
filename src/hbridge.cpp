#include "hbridge.h"

#include "config.h"

namespace HBridge {

static bool s_enabled = false;

void begin() {
  pinMode(PIN_SLEEP, OUTPUT);
  digitalWrite(PIN_SLEEP, LOW);  // Keep driver disabled during init
  s_enabled = false;
}

void enable() {
  digitalWrite(PIN_SLEEP, HIGH);
  s_enabled = true;
}

void disable() {
  digitalWrite(PIN_SLEEP, LOW);
  s_enabled = false;
}

bool isEnabled() {
  return s_enabled;
}

}  // namespace HBridge
