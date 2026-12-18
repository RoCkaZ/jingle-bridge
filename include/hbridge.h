#pragma once

#include <Arduino.h>

namespace HBridge {

void begin();
void enable();
void disable();
bool isEnabled();

}  // namespace HBridge
