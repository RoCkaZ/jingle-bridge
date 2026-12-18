#pragma once

#include <Arduino.h>

namespace BipolarPwm {

void begin();
void start();
void stop();

// Continuous 0..100 brightness for groups A and B (float).
// Mapped to LEDC hardware ticks (16-bit) inside the bipolar period,
// scaled by Settings maxDutyPercent. Constraint: a + b <= 100 (normalized if not).
void setDuties(float dutyAPercent, float dutyBPercent);

void getDuties(float* dutyAPercent, float* dutyBPercent);

}  // namespace BipolarPwm
