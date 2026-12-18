#pragma once

#include <Arduino.h>

#include "config.h"

struct SliderRange {
  float minV = 0;
  float maxV = 100;
};

struct SeqEntry {
  uint16_t uid = 0;  // stable id for live edits; not saved
  uint8_t type = 0;
  bool disabled = false;
  uint16_t durationSec = 20;
  uint8_t brightness = 100;  // % of overall brightness
  int8_t savedPos = -1;      // position in the saved file, -1 if not saved yet
  float p[EFFECT_PARAM_COUNT] = {};
  char name[SEQ_NAME_MAX + 1] = {};
};

// User-adjustable slider limits, shared by every entry of one effect type.
struct TypeLimits {
  SliderRange duration;
  SliderRange brightness;
  SliderRange p[EFFECT_PARAM_COUNT];
};

namespace Sequence {

void begin();  // after Settings::begin()
void loop();   // writes a button-chosen mode once presses stop

uint8_t count();
SeqEntry& entry(uint8_t i);
int indexOfUid(uint16_t uid);
// Bumps whenever entries are added, removed, moved, retyped or replaced.
uint16_t structureRev();

uint8_t globalBrightness();
void setGlobalBrightness(int v);
uint8_t whitePercent();
void setWhitePercent(int v);

// -1 = whole sequence. Solo plays the entry even when it is disabled.
int soloIndex();
void setSolo(int index);
bool isPlayable(int index);
int playableCount();

// Structure edits. Indexes are 0-based. Each marks the sequence unsaved.
int add(uint8_t type, int afterIndex);  // new index, or -1 when full
bool remove(int index);
bool move(int from, int to);
int duplicate(int index);  // index of the copy, or -1 when full
bool changeType(int index, uint8_t type);
void resetToFactory();

void applyTypeDefaults(SeqEntry& e, uint8_t type);
float clampParam(uint8_t type, uint8_t p, float v);

void markDirty();
bool dirty();

bool save(String& err);
// Button presses: remember the current Solo / whole-sequence choice shortly.
void rememberModeSoon();

TypeLimits& limits(uint8_t type);
SliderRange& brightnessLimits();
SliderRange& mixLimits();
bool saveLimits();
void resetLimits();

// Exchange format (docs/SEQUENCE_JSON.md). forUi adds uid/dirty/rev fields.
String toJson(bool forUi, bool pretty = false);
// Checks `body`; when `apply` and there are no errors, replaces the sequence.
// `report` receives {"ok":..,"applied":..,"entries":..,"errors":[..],"warnings":[..]}.
bool importJson(const String& body, bool apply, String& report);

}  // namespace Sequence
