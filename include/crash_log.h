#pragma once

#include <Arduino.h>

namespace CrashLog {

static constexpr uint8_t kSlots = 4;

struct Entry {
  char reason[16];
  char fw[12];
  uint32_t freeHeap;
  uint32_t minFreeHeap;
  uint32_t millisAtBoot;
};

void begin();  // call once at boot — records this reset if abnormal
const Entry* entries();
uint8_t count();
String toJson();

}  // namespace CrashLog
