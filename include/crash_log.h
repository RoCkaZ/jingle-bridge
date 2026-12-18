#pragma once

#include <Arduino.h>

namespace CrashLog {

static constexpr uint8_t kSlots = 6;

// Where loop() was when the controller froze.
enum Stage : uint8_t {
  kStageBoot = 0,
  kStageButton,
  kStageEffect,
  kStageWifi,
  kStageWeb,
  kStageSequence,
  kStageIdle,
};

struct Entry {
  char reason[12];
  char fw[12];
  uint8_t hwCode0;  // chip's own reset code, per CPU
  uint8_t hwCode1;
  bool haveSnapshot;  // the fields below are from just before the restart
  uint8_t stage;
  uint8_t wifiStatus;
  bool apOn;
  bool lightsOn;
  int8_t entryNo;      // 1-based, 0 = nothing playing
  uint8_t effectType;  // 0xFF = none
  uint32_t uptimeSec;
  uint32_t epoch;  // wall clock (UTC seconds), 0 = unknown
  uint32_t freeHeap;
  uint32_t minFreeHeap;
  uint32_t maxLoopGapMs;
  uint32_t actionAgoMs;
  char lastAction[28];
};

void begin();  // once at boot, after Settings::begin()
void setStage(uint8_t stage);
void noteAction(const char* what);
// Once per loop pass: what is playing and how long the previous pass took.
void tick(int entryIndex, int effectType, bool lightsOn, uint32_t loopGapMs);
void clear();
String toJson();

}  // namespace CrashLog
