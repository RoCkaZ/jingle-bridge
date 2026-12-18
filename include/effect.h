#pragma once

#include <Arduino.h>

namespace Effect {

void begin();  // after Sequence::begin()
void loop();

// Box button short press and the web Next button: Solo the next enabled entry,
// after the last one go back to the whole sequence. While off, turns the lights on instead.
void nextMode();
void playWholeSequence();
// -1 = whole sequence.
void setSolo(int index);

// Off = no output at all and the driver chip asleep. Not remembered across restarts.
void setPower(bool on);
void togglePower();
bool isOn();

int currentIndex();  // playing entry, -1 when nothing plays
bool isFading();
const char* currentName();

}  // namespace Effect
