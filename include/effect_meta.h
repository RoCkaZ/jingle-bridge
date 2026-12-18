#pragma once

#include <string.h>
#include <strings.h>

#include "config.h"

struct EffectParamMeta {
  const char* key;  // name used in the sequence JSON file, e.g. "cycleTime"
  const char* label;
  const char* unit;
  const char* help;
  float minV;
  float maxV;
  float step;
  float def;
  bool checkbox;
  // "A|B|C" renders as a pick-one row of buttons; stored value is the 0-based index.
  const char* choices;
  // JSON spellings for the choices, same order, e.g. "none|fadeUp|fadeDown".
  const char* choiceKeys;
};

struct EffectMeta {
  const char* key;  // type name used in the sequence JSON file, e.g. "fading"
  const char* name;
  const char* blurb;
  uint16_t defDurationSec;
  uint8_t defBrightness;
  EffectParamMeta params[EFFECT_PARAM_COUNT];
  uint8_t paramCount;
};

// Type numbers are stored in RAM only; files always use `key`.
enum EffectType : uint8_t {
  kSteadyGlow = 0,
  kFading,
  kAlternatingFlash,
  kSoftBreath,
  kRandomTwinkle,
  kPartyStrobe,
  kCascadeBlink,
  kHeartbeat,
  kSparkleBursts,
};

inline const EffectMeta& effectMeta(uint8_t type) {
  static const EffectMeta kMeta[EFFECT_TYPE_COUNT] = {
      {"steadyGlow", "Steady glow",
       "White and yellow stay lit together. Use the White / Yellow mix at the top to set how much of each.",
       20, 62, {}, 0},
      {"fading", "Fading",
       "Yellow fades up and down, then white. Overlap controls the gap or blend between them.",
       25, 100,
       {{"cycleTime", "Cycle time", "seconds",
         "Time for one color to fade fully in and fully out (half in, half out).",
         0.5f, 30, 0.1f, 1.5f, false, nullptr, nullptr},
        {"overlap", "Overlap", "%",
         "-100%: after one color finishes, wait a full cycle of darkness before the other. "
         "0%: the next color starts the moment the first finishes. "
         "+100%: both colors fade in and out together. "
         "+50%: when one peaks and starts dimming, the other starts rising.",
         -100, 100, 1, 40, false, nullptr, nullptr},
        {"minGlow", "Minimum glow", "%",
         "Lowest level either color reaches (not full black). Both colors share this floor.",
         0, 90, 1, 0, false, nullptr, nullptr},
        {"fadeOutBetweenCycles", "Fade out between cycles", "",
         "On: after white finishes, everything fades out before yellow starts the next cycle. "
         "Off: yellow starts the next cycle while white is still fading, using the same Overlap, "
         "so the light flows into itself without dropping out. Only matters when Overlap is above 0%. "
         "Tip: Off with Overlap 50% gives a smooth, steady swap between the colors.",
         0, 1, 1, 1, true, nullptr, nullptr}},
       4},
      {"alternatingFlash", "Alternating flash",
       "Hard on/off flashes: yellow, pause, white, pause.",
       15, 100,
       {{"onTime", "On time", "ms", "How long each flash stays lit.", 50, 2000, 10, 400, false,
         nullptr, nullptr},
        {"offTime", "Off time", "ms", "Dark time between flashes.", 50, 2000, 10, 50, false,
         nullptr, nullptr}},
       2},
      {"softBreath", "Soft breath",
       "White and yellow brighten and dim together like breathing.",
       20, 100,
       {{"period", "Breath period", "seconds", "One full dim→bright→dim cycle.", 1, 20, 0.1f, 5,
         false, nullptr, nullptr},
        {"minLevel", "Minimum level", "%",
         "Dimmest point of the breath. Can't go above Maximum level — moving it up pushes Maximum along.",
         0, 100, 1, 10, false, nullptr, nullptr},
        {"maxLevel", "Maximum level", "%",
         "Brightest point of the breath. Can't go below Minimum level — moving it down pushes Minimum along.",
         0, 100, 1, 100, false, nullptr, nullptr}},
       3},
      {"randomTwinkle", "Random twinkle",
       "Sparse random sparks on yellow or white.",
       18, 100,
       {{"averageGap", "Average gap", "ms", "Typical wait between spark attempts.", 40, 1000, 10,
         180, false, nullptr, nullptr},
        {"sparkLength", "Spark length", "ms", "How long a spark stays fully lit.", 10, 500, 5, 60,
         false, nullptr, nullptr},
        {"sparkChance", "Spark chance", "%", "Odds that a gap produces a spark.", 5, 100, 1, 55,
         false, nullptr, nullptr},
        {"fadeDown", "Fade down", "",
         "On: a spark dims away gradually after its Spark length. Off: it switches off instantly.",
         0, 1, 1, 1, true, nullptr, nullptr},
        {"fadeDownLength", "Fade-down length", "ms",
         "How long a spark takes to dim away. Only used when Fade down is on.", 20, 2000, 10, 200,
         false, nullptr, nullptr}},
       5},
      {"partyStrobe", "Party strobe",
       "Police-style batches: a batch of blinks on yellow, a gap, then a batch on white — or both together.",
       10, 100,
       {{"blinksPerBatch", "Blinks per batch", "count", "How many blinks in one batch.", 1, 12, 1,
         10, false, nullptr, nullptr},
        {"blinkRate", "Blink rate", "per second",
         "How many blinks per second inside a batch. Sets the spacing; Blink length sets how long each one is lit.",
         1, 20, 0.1f, 20, false, nullptr, nullptr},
        {"gapBetweenBatches", "Gap between batches", "ms",
         "Dark pause after each batch. Applies with or without Both colors together.", 0, 2000, 10,
         0, false, nullptr, nullptr},
        {"bothColorsTogether", "Both colors together", "",
         "On: yellow and white blink together in every batch. Off: batches alternate yellow, white.",
         0, 1, 1, 0, true, nullptr, nullptr},
        {"blinkLength", "Blink length", "ms",
         "How long each single blink stays lit. Can't be longer than the time between blinks (set by Blink rate).",
         10, 1000, 5, 60, false, nullptr, nullptr}},
       5},
      {"cascadeBlink", "Cascade blink",
       "Yellow, then white, then a pause — like a two-step chase.",
       16, 100,
       {{"stepTime", "Step time", "ms", "How long each color's step lasts, including any fade.", 50,
         1500, 10, 250, false, nullptr, nullptr},
        {"pause", "Pause", "ms", "Dark gap after both colors have had their step.", 50, 3000, 10,
         500, false, nullptr, nullptr},
        {"fade", "Fade", "",
         "None: each step switches on and off instantly. Fade up: each step starts dark and rises to full. "
         "Fade down: each step starts full and dims away instead of switching off.",
         0, 2, 1, 0, false, "None|Fade up|Fade down", "none|fadeUp|fadeDown"},
        {"fadeLength", "Fade length", "ms",
         "How long the fade up or fade down takes. It happens inside the Step time, so it can't be longer than a step.",
         10, 1500, 10, 100, false, nullptr, nullptr}},
       4},
      {"heartbeat", "Heartbeat",
       "Double-thump pulse on both colors with a rest between beats.",
       18, 100,
       {{"thumpLength", "Thump length", "ms", "How long each thump stays lit.", 40, 400, 5, 120,
         false, nullptr, nullptr},
        {"gapBetweenThumps", "Gap between thumps", "ms", "Space between the two thumps.", 40, 400,
         5, 100, false, nullptr, nullptr},
        {"restAfterBeat", "Rest after beat", "ms", "Quiet time before the next double thump.", 100,
         3000, 10, 700, false, nullptr, nullptr},
        {"fadeOutLastThump", "Fade out last thump", "",
         "On: the second thump dims away gradually instead of switching off. The first thump is unchanged.",
         0, 1, 1, 0, true, nullptr, nullptr},
        {"fadeOutLength", "Fade-out length", "ms",
         "How long the second thump takes to dim away. It uses the rest time, so it can't be longer than Rest after beat.",
         20, 3000, 10, 300, false, nullptr, nullptr}},
       5},
      {"sparkleBursts", "Sparkle bursts",
       "Dim base light with bright bursts on a timer.",
       20, 100,
       {{"baseLevel", "Base level", "%", "Background glow between bursts.", 0, 100, 1, 25, false,
         nullptr, nullptr},
        {"burstLength", "Burst length", "ms", "How long each bright burst lasts.", 40, 1000, 10,
         150, false, nullptr, nullptr},
        {"timeBetweenBursts", "Time between bursts", "ms",
         "Spacing from one burst start to the next.", 200, 5000, 20, 1200, false, nullptr,
         nullptr}},
       3},
  };
  if (type >= EFFECT_TYPE_COUNT) {
    type = 0;
  }
  return kMeta[type];
}

// Accepts the JSON key ("fading") or the display name ("Fading"), any letter case.
inline int effectTypeFromName(const char* s) {
  if (s == nullptr) {
    return -1;
  }
  for (uint8_t t = 0; t < EFFECT_TYPE_COUNT; ++t) {
    const EffectMeta& m = effectMeta(t);
    if (strcasecmp(s, m.key) == 0 || strcasecmp(s, m.name) == 0) {
      return t;
    }
  }
  return -1;
}

inline int effectParamIndex(uint8_t type, const char* key) {
  const EffectMeta& m = effectMeta(type);
  for (uint8_t p = 0; p < m.paramCount; ++p) {
    if (strcasecmp(key, m.params[p].key) == 0) {
      return p;
    }
  }
  return -1;
}

// Index of `s` inside a "a|b|c" list (case-insensitive), or -1.
inline int choiceIndex(const char* list, const char* s) {
  if (list == nullptr || s == nullptr) {
    return -1;
  }
  int idx = 0;
  const char* start = list;
  const size_t n = strlen(s);
  while (true) {
    const char* bar = strchr(start, '|');
    const size_t len = bar ? static_cast<size_t>(bar - start) : strlen(start);
    if (len == n && strncasecmp(start, s, n) == 0) {
      return idx;
    }
    if (!bar) {
      return -1;
    }
    start = bar + 1;
    ++idx;
  }
}

// Copies choice number `idx` from a "a|b|c" list into out.
inline void choiceAt(const char* list, int idx, char* out, size_t outLen) {
  out[0] = '\0';
  if (list == nullptr || outLen == 0) {
    return;
  }
  const char* start = list;
  for (int i = 0; i < idx; ++i) {
    start = strchr(start, '|');
    if (!start) {
      return;
    }
    ++start;
  }
  const char* bar = strchr(start, '|');
  size_t len = bar ? static_cast<size_t>(bar - start) : strlen(start);
  if (len >= outLen) {
    len = outLen - 1;
  }
  memcpy(out, start, len);
  out[len] = '\0';
}
