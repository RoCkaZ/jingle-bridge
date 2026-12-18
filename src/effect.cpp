#include "effect.h"

#include <math.h>

#include "bipolar_pwm.h"
#include "config.h"
#include "esp_random.h"
#include "settings.h"

namespace Effect {

namespace {

constexpr float kPi = 3.14159265f;

enum class Phase : uint8_t { Run, Fade };

int g_index = -1;
Phase g_phase = Phase::Run;
uint32_t g_phaseStartMs = 0;
uint32_t g_effectStartMs = 0;
float g_fade = 1.0f;
uint32_t g_rng = 1;
uint32_t g_nextTwinkleMs = 0;
bool g_paused = false;
float g_fadePos = 0.0f;
uint32_t g_fadeLastMs = 0;
// Random twinkle: when each color's current spark started (0 = none yet).
uint32_t g_sparkStartA = 0;
uint32_t g_sparkStartB = 0;
bool g_sparkA = false;
bool g_sparkB = false;

const char* kNames[EFFECT_COUNT] = {
    "Steady glow",
    "Fading",
    "Alternating flash",
    "Soft breath",
    "Random twinkle",
    "Party strobe",
    "Cascade blink",
    "Heartbeat",
    "Wave sweep",
    "Sparkle bursts",
};

float clampf(float v, float lo, float hi) {
  if (v < lo) {
    return lo;
  }
  if (v > hi) {
    return hi;
  }
  return v;
}

uint32_t nextRng() {
  g_rng ^= g_rng << 13;
  g_rng ^= g_rng >> 17;
  g_rng ^= g_rng << 5;
  return g_rng;
}

float rand01() {
  return (nextRng() & 0xFFFF) / 65535.0f;
}

void setScaledDuties(float a, float b, float fade) {
  const ShowSettings& show = Settings::showConst();
  // Logical colors: a = yellow, b = white (effects always speak in these terms).
  float yellow = clampf(a, 0, 100);
  float white = clampf(b, 0, 100);

  // Global white/yellow mix. Effects that light both colors at once ask for at
  // most 50 each, so these gains turn a 30% white mix into exactly 30/70.
  // Single-color flashes ask for 100 and are capped, so they only ever dim.
  const float w = clampf(show.whitePercent, 0, 100) / 100.0f;
  yellow = fminf(100.0f, yellow * fminf(2.0f, 2.0f * (1.0f - w)));
  white = fminf(100.0f, white * fminf(2.0f, 2.0f * w));

  if (show.swapColors) {
    const float tmp = yellow;
    yellow = white;
    white = tmp;
  }

  float local = 1.0f;
  if (g_index >= 0 && g_index < EFFECT_COUNT) {
    local = show.effects[g_index].localIntensity / 100.0f;
  }
  const float g = (show.globalBrightness / 100.0f) * local;
  yellow *= g * fade;
  white *= g * fade;
  if (yellow + white > 100.0f) {
    const float s = 100.0f / (yellow + white);
    yellow *= s;
    white *= s;
  }
  BipolarPwm::setDuties(yellow, white);
}

// Triangle 0→1→0 over [0, T]; 0 outside.
float triPulse(float localT, float T) {
  if (localT < 0.0f || localT >= T || T <= 0.0f) {
    return 0.0f;
  }
  const float half = T * 0.5f;
  if (localT < half) {
    return localT / half;
  }
  return 1.0f - (localT - half) / half;
}

// 1 while lit for onMs, then an optional straight-line fade over fadeMs, then 0.
// dtMs = time since the pulse started.
float pulseWithFade(uint32_t dtMs, uint32_t onMs, uint32_t fadeMs) {
  if (dtMs < onMs) {
    return 1.0f;
  }
  if (fadeMs > 0 && dtMs < onMs + fadeMs) {
    return 1.0f - static_cast<float>(dtMs - onMs) / static_cast<float>(fadeMs);
  }
  return 0.0f;
}

// Brightest of every overlapping copy of a repeating triangle pulse.
// localT is time since the most recent start (0..period); pulses last T.
float overlappedTri(float localT, float T, float period) {
  float env = 0.0f;
  for (int k = 0; k < 64; ++k) {
    const float lt = localT + k * period;
    if (lt >= T) {
      break;
    }
    env = fmaxf(env, triPulse(lt, T));
  }
  return env;
}

float applyFloor(float env01, float floorPct) {
  const float f = clampf(floorPct, 0.0f, 90.0f);
  return f + (100.0f - f) * clampf(env01, 0.0f, 1.0f);
}

int findNextAudible(int fromExclusive) {
  for (int step = 1; step <= EFFECT_COUNT; ++step) {
    const int i = (fromExclusive + step) % EFFECT_COUNT;
    if (Settings::isAudible(static_cast<uint8_t>(i))) {
      return i;
    }
  }
  return -1;
}

int findFirstAudible() {
  for (int i = 0; i < EFFECT_COUNT; ++i) {
    if (Settings::isAudible(static_cast<uint8_t>(i))) {
      return i;
    }
  }
  return -1;
}

void startEffect(int index) {
  g_index = index;
  g_phase = Phase::Run;
  g_fade = 1.0f;
  g_effectStartMs = millis();
  g_phaseStartMs = g_effectStartMs;
  g_nextTwinkleMs = g_effectStartMs;
  g_fadePos = 0.0f;
  g_fadeLastMs = g_effectStartMs;
  g_sparkA = false;
  g_sparkB = false;
  if (index >= 0) {
    Serial.printf("Effect %d: %s\n", index, kNames[index]);
  }
}

void advanceFrom(int fromIndex) {
  const int next = findNextAudible(fromIndex);
  if (next < 0) {
    g_index = -1;
    g_phase = Phase::Run;
    g_fade = 0;
    setScaledDuties(0, 0, 0);
    return;
  }

  // Only one audible effect (or next is the same): keep running, no fade.
  if (Settings::audibleCount() <= 1 || next == fromIndex) {
    startEffect(next);
    return;
  }

  startEffect(next);
}

void beginFadeOrContinue() {
  const int next = findNextAudible(g_index);
  if (next < 0) {
    // Nothing else to play — fade to black.
    if (g_phase != Phase::Fade) {
      g_phase = Phase::Fade;
      g_phaseStartMs = millis();
    }
    return;
  }
  if (Settings::audibleCount() <= 1 || next == g_index) {
    startEffect(next);
    return;
  }
  if (g_phase != Phase::Fade) {
    g_phase = Phase::Fade;
    g_phaseStartMs = millis();
  }
}

void renderEffect(int index, uint32_t now, float& outA, float& outB) {
  const EffectSettings& e = Settings::showConst().effects[index];
  const uint32_t t = now - g_effectStartMs;
  outA = 0;
  outB = 0;

  switch (index) {
    case 0: {
      // Both colors at their full shared level; global White/Yellow mix splits it.
      outA = 50.0f;
      outB = 50.0f;
      break;
    }
    case 1: {
      // Fading: p0=cycle sec (in+out), p1=overlap -100..+100, p2=min glow %,
      // p3=fade out between cycles (1) or flow into the next cycle (0)
      const float T = fmaxf(e.p0, 0.5f);
      const float S = clampf(e.p1, -100.0f, 100.0f);
      const float floorPct = clampf(e.p2, 0.0f, 90.0f);
      const bool fadeOutBetween = e.p3 >= 0.5f;
      float envA = 0.0f;
      float envB = 0.0f;

      // Advance a 0..1 position instead of using absolute time, so changing Cycle
      // time or Overlap while it runs doesn't jump to a different point in the cycle.
      const float gap = S <= 0.0f ? (-S / 100.0f) * T : 0.0f;
      const float d = S > 0.0f ? T * (1.0f - S / 100.0f) : 0.0f;
      const bool flow = S > 0.0f && !fadeOutBetween;
      const float cycle = S <= 0.0f ? fmaxf(2.0f * (T + gap), 0.01f)
                          : flow    ? fmaxf(2.0f * d, 0.05f * T)
                                    : fmaxf(T + d, 0.01f);
      const uint32_t dtMs = now - g_fadeLastMs;
      g_fadeLastMs = now;
      if (dtMs < 1000) {
        g_fadePos += (dtMs * 0.001f) / cycle;
        g_fadePos -= floorf(g_fadePos);
      }
      const float u = g_fadePos * cycle;

      if (S <= 0.0f) {
        if (u < T) {
          envA = triPulse(u, T);
        } else if (u >= T + gap && u < 2.0f * T + gap) {
          envB = triPulse(u - T - gap, T);
        }
      } else if (flow) {
        // Yellow starts every `cycle`, white `d` later; each fade still lasts T, so
        // the next cycle's yellow rises while the previous white is still dimming.
        float uB = u - d;
        if (uB < 0.0f) {
          uB += cycle;
        }
        envA = overlappedTri(u, T, cycle);
        envB = overlappedTri(uB, T, cycle);
      } else {
        envA = triPulse(u, T);
        envB = triPulse(u - d, T);
      }

      outA = applyFloor(envA, floorPct);
      outB = applyFloor(envB, floorPct);
      break;
    }
    case 2: {
      const uint32_t onMs = static_cast<uint32_t>(fmaxf(e.p0, 20));
      const uint32_t offMs = static_cast<uint32_t>(fmaxf(e.p1, 20));
      const uint32_t period = onMs + offMs;
      const uint32_t half = period * 2;
      const uint32_t m = t % half;
      if (m < onMs) {
        outA = 100;
      } else if (m >= period && m < period + onMs) {
        outB = 100;
      }
      break;
    }
    case 3: {
      const float period = fmaxf(e.p0, 1.0f);
      const float mn = fminf(clampf(e.p1, 0, 100), clampf(e.p2, 0, 100));
      const float mx = fmaxf(clampf(e.p1, 0, 100), clampf(e.p2, 0, 100));
      const float wave =
          0.5f * (1.0f + sinf(2.0f * kPi * (t * 0.001f) / period));
      const float level = mn + (mx - mn) * wave;
      outA = level * 0.5f;
      outB = level * 0.5f;
      break;
    }
    case 4: {
      // p0 = average gap, p1 = how long a spark stays lit, p2 = chance,
      // p3 = fade down (0/1), p4 = fade-down length
      const uint32_t interval = static_cast<uint32_t>(fmaxf(e.p0, 40));
      const uint32_t litMs = static_cast<uint32_t>(fmaxf(e.p1, 10));
      const float chance = clampf(e.p2, 0, 100) / 100.0f;
      const uint32_t fadeMs =
          e.p3 >= 0.5f ? static_cast<uint32_t>(fmaxf(e.p4, 20)) : 0;
      if (static_cast<int32_t>(now - g_nextTwinkleMs) >= 0) {
        g_nextTwinkleMs =
            now + interval / 2 + static_cast<uint32_t>(rand01() * interval);
        if (rand01() < chance) {
          if (rand01() < 0.5f) {
            g_sparkA = true;
            g_sparkStartA = now;
          } else {
            g_sparkB = true;
            g_sparkStartB = now;
          }
        }
      }
      const float lvA = g_sparkA ? pulseWithFade(now - g_sparkStartA, litMs, fadeMs) : 0.0f;
      const float lvB = g_sparkB ? pulseWithFade(now - g_sparkStartB, litMs, fadeMs) : 0.0f;
      if (lvA <= 0.0f) {
        g_sparkA = false;
      }
      if (lvB <= 0.0f) {
        g_sparkB = false;
      }
      outA = lvA * 100.0f;
      outB = lvB * 100.0f;
      break;
    }
    case 5: {
      // p0 = blinks per batch, p1 = blink Hz, p2 = gap after each batch (ms),
      // p3 = both colors together (0/1), p4 = blink length (ms)
      const uint32_t blinks = static_cast<uint32_t>(clampf(e.p0, 1, 12));
      const float hz = fmaxf(e.p1, 0.5f);
      const uint32_t gapMs = static_cast<uint32_t>(fmaxf(e.p2, 0));
      const bool both = e.p3 >= 0.5f;
      const uint32_t blinkMs = static_cast<uint32_t>(fmaxf(1000.0f / hz, 20.0f));
      // Always leave some dark time between blinks so they stay separate.
      const uint32_t onMs = static_cast<uint32_t>(
          clampf(e.p4, 10.0f, static_cast<float>(blinkMs > 15 ? blinkMs - 10 : 5)));

      const uint32_t burstMs = blinks * blinkMs;
      const uint32_t batch = burstMs + gapMs;
      // Both together: every batch lights both. Otherwise batches alternate colors.
      const uint32_t cycle = both ? batch : batch * 2;
      const uint32_t m = t % cycle;
      const bool second = !both && m >= batch;
      const uint32_t local = second ? (m - batch) : m;
      if (local < burstMs && (local % blinkMs) < onMs) {
        if (both) {
          outA = 50;
          outB = 50;
        } else if (second) {
          outB = 100;
        } else {
          outA = 100;
        }
      }
      break;
    }
    case 6: {
      // p0 = step, p1 = pause, p2 = fade mode (0 none, 1 up, 2 down), p3 = fade length
      const uint32_t step = static_cast<uint32_t>(fmaxf(e.p0, 50));
      const uint32_t pause = static_cast<uint32_t>(fmaxf(e.p1, 50));
      const int mode = static_cast<int>(lroundf(clampf(e.p2, 0, 2)));
      const uint32_t fadeMs = static_cast<uint32_t>(
          clampf(e.p3, 1.0f, static_cast<float>(step)));
      const uint32_t period = step * 2 + pause;
      const uint32_t m = t % period;
      if (m < step * 2) {
        const uint32_t inStep = m % step;
        float lv = 1.0f;
        if (mode == 1 && inStep < fadeMs) {
          lv = static_cast<float>(inStep) / static_cast<float>(fadeMs);
        } else if (mode == 2 && inStep >= step - fadeMs) {
          lv = static_cast<float>(step - inStep) / static_cast<float>(fadeMs);
        }
        if (m < step) {
          outA = 100.0f * lv;
        } else {
          outB = 100.0f * lv;
        }
      }
      break;
    }
    case 7: {
      // p0 = thump, p1 = gap, p2 = rest, p3 = fade out last thump, p4 = fade length
      const uint32_t beat = static_cast<uint32_t>(fmaxf(e.p0, 40));
      const uint32_t gap = static_cast<uint32_t>(fmaxf(e.p1, 40));
      const uint32_t rest = static_cast<uint32_t>(fmaxf(e.p2, 100));
      const uint32_t fadeMs =
          e.p3 >= 0.5f
              ? static_cast<uint32_t>(clampf(e.p4, 20.0f, static_cast<float>(rest)))
              : 0;
      const uint32_t period = beat * 2 + gap + rest;
      const uint32_t m = t % period;
      float lv = 0.0f;
      if (m < beat) {
        lv = 1.0f;
      } else if (m >= beat + gap) {
        lv = pulseWithFade(m - beat - gap, beat, fadeMs);
      }
      outA = 50.0f * lv;
      outB = 50.0f * lv;
      break;
    }
    case 8: {
      // Wave sweep: raised-cosine ridge slides A↔B; both stay >= minimum glow.
      const float hz = fmaxf(e.p0, 0.05f);
      const float sharp = clampf(e.p1, 0.0f, 100.0f) / 100.0f;
      const float floorPct = clampf(e.p2, 0.0f, 80.0f);
      const float phase =
          clampf(0.5f * (1.0f + sinf(2.0f * kPi * hz * t * 0.001f)), 0.0f, 1.0f);
      // Sharpen around the peak; clamp bases so powf never sees 0^frac edge cases.
      const float expn = 0.5f + sharp * 2.5f;
      const float peak = powf(fmaxf(phase, 1e-6f), expn);
      const float other = powf(fmaxf(1.0f - phase, 1e-6f), expn);
      const float sum = peak + other;
      const float mixA = (sum > 1e-6f) ? (peak / sum) : 0.5f;
      const float mixB = (sum > 1e-6f) ? (other / sum) : 0.5f;
      const float span = 100.0f - floorPct;
      outA = floorPct + span * mixA;
      outB = floorPct + span * mixB;
      break;
    }
    case 9: {
      const float base = clampf(e.p0, 0, 100);
      const uint32_t burst = static_cast<uint32_t>(fmaxf(e.p1, 40));
      const uint32_t every = static_cast<uint32_t>(fmaxf(e.p2, burst + 50));
      const uint32_t m = t % every;
      float level = base;
      if (m < burst) {
        level = 100;
      }
      outA = level * 0.5f;
      outB = level * 0.5f;
      break;
    }
    default:
      break;
  }
}

}  // namespace

void begin() {
  g_rng = esp_random() | 1U;
  g_paused = false;
  startEffect(findFirstAudible());
}

void reloadFromSettings() {
  if (g_paused) {
    return;
  }
  // Cancel any in-progress playlist fade so Solo/Disable can't leave us stuck.
  g_phase = Phase::Run;
  g_fade = 1.0f;

  const int solo = Settings::soloIndex();
  if (solo >= 0) {
    if (g_index != solo) {
      setScaledDuties(0, 0, 0);  // brief off avoids current spike / brownout
      startEffect(solo);
    }
    return;
  }
  if (g_index < 0 || !Settings::isAudible(static_cast<uint8_t>(g_index))) {
    startEffect(findFirstAudible());
  }
}

void setSoloMode(int id) {
  if (id < 0 || id >= EFFECT_COUNT) {
    Settings::clearSolo();
  } else {
    Settings::setSolo(static_cast<uint8_t>(id));
  }
  reloadFromSettings();
}

void skipToNext() {
  if (g_paused) {
    return;
  }
  beginFadeOrContinue();
}

void buttonShortPress() {
  if (g_paused) {
    g_paused = false;
    Serial.println(F("Show resumed"));
    return;
  }

  const int curSolo = Settings::soloIndex();
  if (curSolo < 0) {
    setSoloMode(0);
    Serial.println(F("Button: solo effect 0"));
    return;
  }
  if (curSolo >= EFFECT_COUNT - 1) {
    setSoloMode(-1);
    Serial.println(F("Button: auto-cycle mode"));
    return;
  }
  setSoloMode(curSolo + 1);
  Serial.printf("Button: solo effect %d\n", curSolo + 1);
}

void togglePause() {
  g_paused = !g_paused;
  if (g_paused) {
    setScaledDuties(0, 0, 0);
    Serial.println(F("Show paused (LEDs off)"));
  } else {
    Serial.println(F("Show resumed"));
  }
}

bool isPaused() {
  return g_paused;
}

bool isAutoCycle() {
  return !Settings::anySolo();
}

int currentIndex() {
  return g_index;
}

bool isFading() {
  return g_phase == Phase::Fade;
}

const char* currentName() {
  if (g_paused) {
    return "Paused";
  }
  if (g_index < 0 || g_index >= EFFECT_COUNT) {
    return "Off";
  }
  return kNames[g_index];
}

float fadeLevel() {
  return g_fade;
}

void loop() {
  const uint32_t now = millis();

  if (g_paused) {
    setScaledDuties(0, 0, 0);
    return;
  }

  if (g_index < 0) {
    setScaledDuties(0, 0, 0);
    const int first = findFirstAudible();
    if (first >= 0) {
      startEffect(first);
    }
    return;
  }

  if (!Settings::isAudible(static_cast<uint8_t>(g_index)) &&
      g_phase != Phase::Fade) {
    beginFadeOrContinue();
  }

  if (g_phase == Phase::Run) {
    const uint32_t durMs =
        static_cast<uint32_t>(Settings::showConst().effects[g_index].durationSec) *
        1000UL;
    if (now - g_effectStartMs >= durMs) {
      beginFadeOrContinue();
    }
  }

  if (g_phase == Phase::Fade) {
    const float u =
        (now - g_phaseStartMs) / static_cast<float>(EFFECT_FADE_MS);
    if (u >= 1.0f) {
      g_fade = 0.0f;
      advanceFrom(g_index);
    } else {
      const float x = clampf(u, 0.0f, 1.0f);
      const float s = x * x * (3.0f - 2.0f * x);
      g_fade = 1.0f - s;
    }
  } else {
    g_fade = 1.0f;
  }

  float a = 0;
  float b = 0;
  if (g_index >= 0) {
    renderEffect(g_index, now, a, b);
  }
  setScaledDuties(a, b, g_fade);
}

}  // namespace Effect

