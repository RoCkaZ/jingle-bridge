#pragma once

#include "config.h"

struct EffectParamMeta {
  const char* key;
  const char* label;
  const char* unit;
  const char* help;
  float minV;
  float maxV;
  float step;
  bool checkbox;
  // "A|B|C" renders as a pick-one row of buttons; value is the 0-based index.
  const char* choices;
};

struct EffectMeta {
  const char* name;
  const char* blurb;
  EffectParamMeta params[EFFECT_PARAM_COUNT];
  uint8_t paramCount;
};

inline const EffectMeta& effectMeta(uint8_t id) {
  static const EffectMeta kMeta[EFFECT_COUNT] = {
      {"Steady glow",
       "White and yellow stay lit together. Use the White / Yellow mix at the top to set how much of each.",
       {},
       0},
      {"Fading",
       "Yellow fades up and down, then white. Overlap controls the gap or blend between them.",
       {{"p0", "Cycle time", "seconds",
         "Time for one color to fade fully in and fully out (half in, half out).",
         0.5f, 30, 0.1f, false, nullptr},
        {"p1", "Overlap", "%",
         "-100%: after one color finishes, wait a full cycle of darkness before the other. "
         "0%: the next color starts the moment the first finishes. "
         "+100%: both colors fade in and out together. "
         "+50%: when one peaks and starts dimming, the other starts rising.",
         -100, 100, 1, false, nullptr},
        {"p2", "Minimum glow", "%",
         "Lowest level either color reaches (not full black). Both colors share this floor.",
         0, 90, 1, false, nullptr},
        {"p3", "Fade out between cycles", "",
         "On: after white finishes, everything fades out before yellow starts the next cycle. "
         "Off: yellow starts the next cycle while white is still fading, using the same Overlap, "
         "so the light flows into itself without dropping out. Only matters when Overlap is above 0%.",
         0, 1, 1, true, nullptr}},
       4},
      {"Alternating flash",
       "Hard on/off flashes: yellow, pause, white, pause.",
       {{"p0", "On time", "ms", "How long each flash stays lit.", 50, 2000, 10, false, nullptr},
        {"p1", "Off time", "ms", "Dark time between flashes.", 50, 2000, 10, false, nullptr}},
       2},
      {"Soft breath",
       "White and yellow brighten and dim together like breathing.",
       {{"p0", "Breath period", "seconds", "One full dim→bright→dim cycle.", 1, 20, 0.1f, false,
         nullptr},
        {"p1", "Minimum level", "%",
         "Dimmest point of the breath. Can't go above Maximum level — moving it up pushes Maximum along.",
         0, 100, 1, false, nullptr},
        {"p2", "Maximum level", "%",
         "Brightest point of the breath. Can't go below Minimum level — moving it down pushes Minimum along.",
         0, 100, 1, false, nullptr}},
       3},
      {"Random twinkle",
       "Sparse random sparks on yellow or white.",
       {{"p0", "Average gap", "ms", "Typical wait between spark attempts.", 40, 1000, 10, false,
         nullptr},
        {"p1", "Spark length", "ms", "How long a spark stays fully lit.", 10, 500, 5, false, nullptr},
        {"p2", "Spark chance", "%", "Odds that a gap produces a spark.", 5, 100, 1, false, nullptr},
        {"p3", "Fade down", "",
         "On: a spark dims away gradually after its Spark length. Off: it switches off instantly.",
         0, 1, 1, true, nullptr},
        {"p4", "Fade-down length", "ms",
         "How long a spark takes to dim away. Only used when Fade down is on.", 20, 2000, 10, false,
         nullptr}},
       5},
      {"Party strobe",
       "Police-style batches: a batch of blinks on yellow, a gap, then a batch on white — or both together.",
       {{"p0", "Blinks per batch", "count", "How many blinks in one batch.", 1, 12, 1, false,
         nullptr},
        {"p1", "Blink rate", "Hz",
         "How many blinks per second inside a batch. Sets the spacing; Blink length sets how long each one is lit.",
         1, 20, 0.1f, false, nullptr},
        {"p2", "Gap between batches", "ms",
         "Dark pause after each batch. Applies with or without Both colors together.", 0, 2000, 10,
         false, nullptr},
        {"p3", "Both colors together", "",
         "On: yellow and white blink together in every batch. Off: batches alternate yellow, white.",
         0, 1, 1, true, nullptr},
        {"p4", "Blink length", "ms",
         "How long each single blink stays lit. Can't be longer than the time between blinks (set by Blink rate).",
         10, 1000, 5, false, nullptr}},
       5},
      {"Cascade blink",
       "Yellow, then white, then a pause — like a two-step chase.",
       {{"p0", "Step time", "ms", "How long each color's step lasts, including any fade.", 50, 1500,
         10, false, nullptr},
        {"p1", "Pause", "ms", "Dark gap after both colors have had their step.", 50, 3000, 10, false,
         nullptr},
        {"p2", "Fade", "",
         "None: each step switches on and off instantly. Fade up: each step starts dark and rises to full. "
         "Fade down: each step starts full and dims away instead of switching off.",
         0, 2, 1, false, "None|Fade up|Fade down"},
        {"p3", "Fade length", "ms",
         "How long the fade up or fade down takes. It happens inside the Step time, so it can't be longer than a step.",
         10, 1500, 10, false, nullptr}},
       4},
      {"Heartbeat",
       "Double-thump pulse on both colors with a rest between beats.",
       {{"p0", "Thump length", "ms", "How long each thump stays lit.", 40, 400, 5, false, nullptr},
        {"p1", "Gap between thumps", "ms", "Space between the two thumps.", 40, 400, 5, false,
         nullptr},
        {"p2", "Rest after beat", "ms", "Quiet time before the next double thump.", 100, 3000, 10,
         false, nullptr},
        {"p3", "Fade out last thump", "",
         "On: the second thump dims away gradually instead of switching off. The first thump is unchanged.",
         0, 1, 1, true, nullptr},
        {"p4", "Fade-out length", "ms",
         "How long the second thump takes to dim away. It uses the rest time, so it can't be longer than Rest after beat.",
         20, 3000, 10, false, nullptr}},
       5},
      {"Wave sweep",
       "A bright ridge slides smoothly from yellow toward white and back — always mixed, never a hard hand-off.",
       {{"p0", "Sweep speed", "Hz", "How fast the bright ridge travels back and forth.", 0.05f, 2,
         0.05f, false, nullptr},
        {"p1", "Peak sharpness", "%",
         "Low = wide soft blend. High = a tighter bright peak with more of the other color dim.",
         0, 100, 1, false, nullptr},
        {"p2", "Minimum glow", "%", "Neither color drops below this while the wave moves.", 0, 80, 1,
         false, nullptr}},
       3},
      {"Sparkle bursts",
       "Dim base light with bright bursts on a timer.",
       {{"p0", "Base level", "%", "Background glow between bursts.", 0, 100, 1, false, nullptr},
        {"p1", "Burst length", "ms", "How long each bright burst lasts.", 40, 1000, 10, false,
         nullptr},
        {"p2", "Time between bursts", "ms", "Spacing from one burst start to the next.", 200, 5000, 20,
         false, nullptr}},
       3},
  };
  if (id >= EFFECT_COUNT) {
    id = 0;
  }
  return kMeta[id];
}
