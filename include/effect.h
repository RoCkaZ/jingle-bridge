#pragma once

#include <Arduino.h>

namespace Effect {

void begin();
void loop();

// Web / playlist: fade then next audible (auto-cycle mode).
void skipToNext();

// Physical button short-press: solo-cycle 0..last, then auto-cycle.
// If paused, resumes instead.
void buttonShortPress();

// Physical button long-press: pause (LEDs off) or resume.
void togglePause();

bool isPaused();

// Re-sync running effect after Disable/Solo/settings changes.
void reloadFromSettings();

// Exclusive solo: id 0..EFFECT_COUNT-1, or -1 to clear (auto-cycle).
void setSoloMode(int id);

int currentIndex();
bool isFading();
bool isAutoCycle();  // true when no solo is active
const char* currentName();
float fadeLevel();

}  // namespace Effect
