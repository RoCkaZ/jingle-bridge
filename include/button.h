#pragma once

#include <Arduino.h>

namespace Button {

void begin();

// Call every loop. Debounced.
// Short: release before long-press time (ignored if long already fired).
// Long: fires once after BUTTON_LONG_PRESS_MS while still held.
bool wasShortPress();
bool wasLongPress();

}  // namespace Button
