#include "button.h"

#include "config.h"

namespace Button {

static bool s_raw = false;
static bool s_stable = false;
static bool s_shortEvent = false;
static bool s_doubleEvent = false;
static bool s_longEvent = false;
static bool s_longFired = false;
static uint32_t s_lastEdgeMs = 0;
static uint32_t s_pressStartMs = 0;
static uint32_t s_lastShortMs = 0;
static bool s_haveLastShort = false;
static bool s_ignoreUntilRelease = false;

void begin() {
  pinMode(PIN_BUTTON, INPUT_PULLUP);
  s_raw = digitalRead(PIN_BUTTON) == LOW;
  s_stable = s_raw;
  s_shortEvent = false;
  s_doubleEvent = false;
  s_longEvent = false;
  s_longFired = false;
  s_haveLastShort = false;
  s_ignoreUntilRelease = false;
  s_lastEdgeMs = millis();
  s_pressStartMs = s_lastEdgeMs;
}

void ignoreUntilRelease() {
  s_ignoreUntilRelease = true;
  s_shortEvent = false;
  s_doubleEvent = false;
  s_longEvent = false;
  s_longFired = true;
  s_haveLastShort = false;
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
        // The first press of a double press has already been reported as a short press.
        if (s_haveLastShort && now - s_lastShortMs <= BUTTON_DOUBLE_PRESS_MS) {
          s_doubleEvent = true;
          s_haveLastShort = false;
        } else {
          s_shortEvent = true;
          s_haveLastShort = true;
          s_lastShortMs = now;
        }
      }
    }
  }

  if (s_stable && !s_longFired &&
      (now - s_pressStartMs) >= BUTTON_LONG_PRESS_MS) {
    s_longFired = true;
    s_longEvent = true;
    s_haveLastShort = false;
  }

  if (s_ignoreUntilRelease) {
    s_shortEvent = false;
    s_doubleEvent = false;
    s_longEvent = false;
    s_longFired = true;
    s_haveLastShort = false;
    if (!s_stable && !s_raw) {
      s_ignoreUntilRelease = false;
      s_longFired = false;
    }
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

bool wasDoublePress() {
  poll();
  if (s_doubleEvent) {
    s_doubleEvent = false;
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
