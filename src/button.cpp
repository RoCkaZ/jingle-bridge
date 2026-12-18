#include "button.h"

#include "config.h"

namespace Button {

static bool s_raw = false;
static bool s_stable = false;
static bool s_shortEvent = false;
static bool s_longEvent = false;
static bool s_longFired = false;
static uint32_t s_lastEdgeMs = 0;
static uint32_t s_pressStartMs = 0;

void begin() {
  pinMode(PIN_BUTTON, INPUT_PULLUP);
  s_raw = digitalRead(PIN_BUTTON) == LOW;
  s_stable = s_raw;
  s_shortEvent = false;
  s_longEvent = false;
  s_longFired = false;
  s_lastEdgeMs = millis();
  s_pressStartMs = s_lastEdgeMs;
}

static void poll() {
  const bool rawPressed = digitalRead(PIN_BUTTON) == LOW;
  const uint32_t now = millis();

  if (rawPressed != s_raw) {
    s_raw = rawPressed;
    s_lastEdgeMs = now;
  }

  if ((now - s_lastEdgeMs) >= BUTTON_DEBOUNCE_MS && s_raw != s_stable) {
    const bool wasDown = s_stable;
    s_stable = s_raw;
    if (!wasDown && s_stable) {
      s_pressStartMs = now;
      s_longFired = false;
    } else if (wasDown && !s_stable) {
      if (!s_longFired) {
        s_shortEvent = true;
      }
    }
  }

  if (s_stable && !s_longFired &&
      (now - s_pressStartMs) >= BUTTON_LONG_PRESS_MS) {
    s_longFired = true;
    s_longEvent = true;
  }
}

bool wasShortPress() {
  poll();
  if (s_shortEvent) {
    s_shortEvent = false;
    return true;
  }
  return false;
}

bool wasLongPress() {
  poll();
  if (s_longEvent) {
    s_longEvent = false;
    return true;
  }
  return false;
}

}  // namespace Button
