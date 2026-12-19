#pragma once

#include <Arduino.h>

namespace Button {

void begin();

// After a power-on hold, throw away events until the button is released.
// The release itself is ignored, so it does not count as a press.
void ignoreUntilRelease();

// Call every loop. Debounced.
// Short: release before long-press time (ignored if long already fired).
// Long: fires once after BUTTON_LONG_PRESS_MS while still held.
// Double: second short press within BUTTON_DOUBLE_PRESS_MS of the first. The first
// press was already reported as a short press.
bool wasShortPress();
bool wasDoublePress();
bool wasLongPress();

}  // namespace Button
