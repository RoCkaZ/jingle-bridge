#include "bipolar_pwm.h"

#include <math.h>

#include "config.h"
#include "driver/ledc.h"
#include "settings.h"

namespace BipolarPwm {

// Hardware-only bipolar PWM: no interrupts. Two LEDC channels share one timer.
// IN1 is high for [0, A); IN2 is high for [A, A+B); both low for the rest of the period.
// Channel B uses hpoint = A so the two pulses never overlap.

static constexpr ledc_mode_t kMode = LEDC_LOW_SPEED_MODE;
static constexpr ledc_timer_t kTimer = LEDC_TIMER_0;
static constexpr ledc_channel_t kChanA = LEDC_CHANNEL_0;
static constexpr ledc_channel_t kChanB = LEDC_CHANNEL_1;
static constexpr ledc_timer_bit_t kResBits = LEDC_TIMER_16_BIT;
static constexpr uint32_t kTicks = 1UL << 16;

static float s_dutyA = 0;
static float s_dutyB = 0;
static uint32_t s_ticksA = UINT32_MAX;
static uint32_t s_ticksB = UINT32_MAX;
static bool s_ready = false;
static bool s_running = false;

static void applyTicks(uint32_t ticksA, uint32_t ticksB) {
  if (!s_ready) {
    return;
  }
  if (ticksA == s_ticksA && ticksB == s_ticksB) {
    return;
  }
  s_ticksA = ticksA;
  s_ticksB = ticksB;
  ledc_set_duty_with_hpoint(kMode, kChanA, ticksA, 0);
  ledc_set_duty_with_hpoint(kMode, kChanB, ticksB, ticksA);
  ledc_update_duty(kMode, kChanA);
  ledc_update_duty(kMode, kChanB);
}

static void recompute(float dutyAPercent, float dutyBPercent) {
  dutyAPercent = constrain(dutyAPercent, 0.0f, 100.0f);
  dutyBPercent = constrain(dutyBPercent, 0.0f, 100.0f);
  const float sum = dutyAPercent + dutyBPercent;
  if (sum > 100.0f) {
    dutyAPercent *= 100.0f / sum;
    dutyBPercent *= 100.0f / sum;
  }
  s_dutyA = dutyAPercent;
  s_dutyB = dutyBPercent;

  if (!s_running) {
    applyTicks(0, 0);
    return;
  }

  const float maxDuty = static_cast<float>(constrain(
      Settings::hardwareConst().maxDutyPercent, MAX_DUTY_PERCENT_MIN, MAX_DUTY_PERCENT_MAX));
  const float maxTicks = (kTicks * maxDuty) / 100.0f;
  uint32_t ticksA = static_cast<uint32_t>(lroundf((dutyAPercent / 100.0f) * maxTicks));
  uint32_t ticksB = static_cast<uint32_t>(lroundf((dutyBPercent / 100.0f) * maxTicks));
  // Leave one tick spare so B's pulse can never wrap into the next period.
  if (ticksA + ticksB > kTicks - 1) {
    ticksB = (ticksA >= kTicks - 1) ? 0 : (kTicks - 1 - ticksA);
  }
  applyTicks(ticksA, ticksB);
}

void begin() {
  ledc_timer_config_t timer = {};
  timer.speed_mode = kMode;
  timer.duty_resolution = kResBits;
  timer.timer_num = kTimer;
  timer.freq_hz = BIPOLAR_PWM_HZ;
  timer.clk_cfg = LEDC_AUTO_CLK;
  ESP_ERROR_CHECK(ledc_timer_config(&timer));

  ledc_channel_config_t ch = {};
  ch.speed_mode = kMode;
  ch.timer_sel = kTimer;
  ch.duty = 0;
  ch.hpoint = 0;

  ch.channel = kChanA;
  ch.gpio_num = PIN_IN1;
  ESP_ERROR_CHECK(ledc_channel_config(&ch));

  ch.channel = kChanB;
  ch.gpio_num = PIN_IN2;
  ESP_ERROR_CHECK(ledc_channel_config(&ch));

  s_ready = true;
  applyTicks(0, 0);
}

void start() {
  s_running = true;
  recompute(s_dutyA, s_dutyB);
}

void stop() {
  s_running = false;
  applyTicks(0, 0);
}

void setDuties(float dutyAPercent, float dutyBPercent) {
  recompute(dutyAPercent, dutyBPercent);
}

void getDuties(float* dutyAPercent, float* dutyBPercent) {
  if (dutyAPercent != nullptr) {
    *dutyAPercent = s_dutyA;
  }
  if (dutyBPercent != nullptr) {
    *dutyBPercent = s_dutyB;
  }
}

}  // namespace BipolarPwm
