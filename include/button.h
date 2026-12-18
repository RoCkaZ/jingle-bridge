#pragma once

#include <Arduino.h>

namespace Button {

void begin();

// Call every loop. Debounced.
// Short: release before long-press time (ignored if long already fired).
// Long: fires once after BUTTON_LONG_PRESS_MS while still held.
// Double: second short press within BUTTON_DOUBLE_PRESS_MS of the first. The first
// press was already reported as a short press.
bool wasShortPress();
bool wasDoublePress();
bool wasLongPress();

}  // namespace Button
