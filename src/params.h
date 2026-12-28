#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstring>

#define LATENIGHTFM_VERSION "0.2.1"
namespace latenightfm {
enum Global {
    Algorithm,
    Feedback,
    Transpose,
    Volume,
    Tune,
    Bend,
    Shape,
    Speed,
    Delay,
    Depth,
    Wheel,
    Tremolo,
    Globals
};
enum Field {
    Level,
    Ratio,
    Wave,
    Detune,
    Fine,
    Fixed,
    Attack,
    Decay,
    Sustain,
    Tail,
    Release,
    Shift,
    Velocity,
    RateScale,
    Scaling,
    Am,
    Range,
    Enabled,
    Fields
};
constexpr int op(int n, Field f = Level) {
    return Globals + (n - 1) * Fields + f;
}
// The original four operator blocks stay at IDs 12 through 83.
constexpr int Original = Globals + 4 * Fields;
enum Performance {
    Body = Original,
    Bite,
    EdgeDecay,
    Touch,
    Pressure,
    Glide,
    Mode,
    Retrigger,
    WheelTone,
    ExpressionRoute,
    PitchEnv,
    PitchTime,
    Sync,
    LfoReset,
    LfoTone,
    LfoRoute,
    Morph,
    MorphTo,
    Variation
};
constexpr int Count = Variation + 24, Pages = Count / 6, PlayPage = Original / 6, BPage = Variation / 6;
constexpr int bField(int n, int slot = 0) {
    return Variation + (n - 1) * 6 + slot;
}
constexpr Field blendFields[] = {Level, Attack, Decay, Sustain, Tail, Release};
constexpr const char *targets[] = {"2+4", "Mods", "OP1", "OP2", "OP3", "OP4", "All"};
constexpr const char *modes[] = {"Poly", "Mono", "Legato"};
constexpr const char *divisions[] = {"Free", "1/32", "1/16", "1/8T",  "1/8",    "1/8D",
                                     "1/4T", "1/4",  "1/2",  "1 bar", "2 bars", "4 bars"};
constexpr double cyclesPerBeat[] = {0, 8, 4, 3, 2, 4. / 3., 1.5, 1, .5, .25, .125, .0625};
constexpr const char *resets[] = {"Phrase", "Key", "Song"};
constexpr int glideMs(int v) {
    return v * 4;
}
constexpr int pitchMs(int v) {
    return (v + 1) * 5;
}
using Patch = std::array<int, Count>;
struct Param {
    const char *name;
    int lo, hi;
};
constexpr Param params[] = {
    {"Algorithm", 1, 8},  {"Feedback", 0, 7},   {"Transpose", -24, 24}, {"Output", 0, 100}, {"Tune", -100, 100},
    {"Bend", 0, 24},      {"Shape", 0, 3},      {"Speed", 0, 99},       {"Delay", 0, 99},   {"Pitch", 0, 99},
    {"Wheel", 0, 99},     {"Tremolo", 0, 99},   {"Level", 0, 99},       {"Ratio", 0, 63},   {"Wave", 1, 8},
    {"Detune", -3, 3},    {"Fine", 0, 15},      {"Mode", 0, 1},         {"Attack", 0, 31},  {"Decay 1", 0, 31},
    {"Level 1", 0, 15},   {"Decay 2", 0, 31},   {"Release", 1, 15},     {"Shift", 0, 3},    {"Velocity", 0, 7},
    {"Rate scale", 0, 3}, {"Key scale", 0, 99}, {"AM", 0, 1},           {"Hz range", 0, 7}, {"Active", 0, 1}};
constexpr Param performance[] = {
    {"Body", -24, 24},     {"Bite", -24, 24},   {"Decay", -15, 15}, {"Touch", -7, 7},      {"Pressure", -32, 32},
    {"Glide", 0, 125},     {"Voice", 0, 2},     {"Retrig", 0, 1},   {"Wheel FM", -32, 32}, {"FM route", 0, 6},
    {"Pitch EG", -24, 24}, {"EG time", 0, 119}, {"Sync", 0, 11},    {"Reset", 0, 2},       {"LFO FM", -32, 32},
    {"LFO dest", 0, 6},    {"Morph", 0, 100},   {"Morph to", 0, 8}};
static_assert(Original == 84 && sizeof(performance) / sizeof(*performance) == Variation - Original);
constexpr const Param &spec(int i) {
    if (i >= Variation)
        return params[int(Globals) + blendFields[(i - Variation) % 6]];
    if (i >= Original)
        return performance[i - Original];
    return params[i < Globals ? i : Globals + (i - Globals) % Fields];
}
constexpr int field(int i) {
    return i < Globals || i >= Original ? -1 : (i - Globals) % Fields;
}
constexpr const char *pages[] = {"Tone",     "LFO",       "OP1 Pitch", "OP1 EG", "OP1 Touch", "OP2 Pitch",
                                 "OP2 EG",   "OP2 Touch", "OP3 Pitch", "OP3 EG", "OP3 Touch", "OP4 Pitch",
                                 "OP4 EG",   "OP4 Touch", "Play",      "Voice",  "Motion",    "B1 Shape",
                                 "B2 Shape", "B3 Shape",  "B4 Shape"};
static_assert(sizeof(pages) / sizeof(*pages) == Pages);
constexpr const char *shapes[] = {"Saw", "Square", "Triangle", "Random"};
constexpr double ratios[] = {.50,   .71,   .78,   .87,   1,     1.41,  1.57,  1.73,  2,     2.82,  3,
                             3.14,  3.46,  4,     4.24,  4.71,  5,     5.19,  5.65,  6,     6.28,  6.92,
                             7,     7.07,  7.85,  8,     8.48,  8.65,  9,     9.42,  9.89,  10,    10.38,
                             10.99, 11,    11.30, 12,    12.11, 12.56, 12.72, 13,    13.84, 14,    14.10,
                             14.13, 15,    15.55, 15.57, 15.70, 16.96, 17.27, 17.30, 18.37, 18.84, 19.03,
                             19.78, 20.41, 20.76, 21.20, 21.98, 22.49, 23.55, 24.22, 25.95};
inline double multiplier(int coarse, int fine) {
    // A half multiple has only eight distinct fine steps.
    if (coarse < 4)
        return ratios[coarse] * (1.0 + std::min(fine, 7) / 8.0);
    // The sorted coarse values interleave the four multiplier series.
    constexpr unsigned char series[] = {0, 1, 2, 3, 0, 1, 2, 3, 0, 1, 0, 2, 3, 0, 1, 2, 0, 3, 1, 0, 2, 3,
                                        0, 1, 2, 0, 1, 3, 0, 2, 1, 0, 3, 2, 0, 1, 0, 3, 2, 1, 0, 3, 0, 1,
                                        2, 0, 1, 3, 2, 1, 2, 3, 1, 2, 3, 1, 2, 3, 1, 2, 3, 2, 3, 3};
    constexpr double steps[] = {1., 1.413, 1.57, 1.73};
    return ratios[coarse] + steps[series[coarse]] * (fine / 16.0);
}
inline int fixedHz(int coarse, int fine, int range) {
    return (std::max(8, (coarse / 4) * 16 + fine)) << range;
}
inline const char *variationName(int i);
inline void format(int i, int v, char *s, size_t n) {
    if (i == Mode || i == Sync || i == LfoReset || i == ExpressionRoute || i == LfoRoute || i == MorphTo)
        std::snprintf(s, n, "%s",
                      i == Mode       ? modes[v]
                      : i == Sync     ? divisions[v]
                      : i == LfoReset ? resets[v]
                      : i == MorphTo  ? variationName(v)
                                      : targets[v]);
    else if (i == Glide || i == PitchTime)
        std::snprintf(s, n, "%dms", i == Glide ? glideMs(v) : pitchMs(v));
    else if (i == Retrigger)
        std::snprintf(s, n, "%s", v ? "On" : "Off");
    else if (i == Morph)
        std::snprintf(s, n, "%d%%", v);
    else if (i >= Original && i < Variation && spec(i).lo < 0)
        std::snprintf(s, n, "%+d", v);
    else if (i == Shape)
        std::snprintf(s, n, "%s", shapes[v]);
    else if (field(i) == Ratio)
        std::snprintf(s, n, "%.2fx", ratios[v]);
    else if (field(i) == Wave)
        std::snprintf(s, n, "W%d", v);
    else if (field(i) == Fixed)
        std::snprintf(s, n, "%s", v ? "Fixed" : "Ratio");
    else if (field(i) == Am || field(i) == Enabled)
        std::snprintf(s, n, "%s", v ? "On" : "Off");
    else if (field(i) == Range)
        std::snprintf(s, n, "%d", 255 << v);
    else if (i == Transpose || field(i) == Detune || i == Tune)
        std::snprintf(s, n, "%+d", v);
    else
        std::snprintf(s, n, "%d", v);
}
struct Preset {
    const char *name;
    const char *key;
    Patch data;
};
constexpr Patch withVariation(Patch p) {
    p[PitchTime] = 4;
    for (int n = 1; n <= 4; n++) {
        for (int j = 0; j < 6; ++j)
            p[bField(n, j)] = p[op(n, blendFields[j])];
        // Start B as a brighter, more sustained variation of this sound.
        if (n > 1 && p[bField(n)]) {
            p[bField(n)] = std::min(99, p[bField(n)] + (n == 2 ? 10 : 5));
            p[bField(n, 2)] = std::max(0, p[bField(n, 2)] - 3);
        }
    }
    return p;
}
constexpr Patch bass = withVariation({2, 7, -12, 78, 0, 2, 2,  25, 0, 7,  50, 0, 99, 0,  1, 0,  0, 0, 31, 9, 0,
                                      0, 8, 0,   0,  1, 0, 0,  0,  1, 74, 0,  1, 0,  0,  0, 31, 9, 0, 0,  8, 0,
                                      1, 1, 0,   0,  0, 1, 71, 4,  5, -3, 0,  0, 31, 17, 0, 0,  8, 0, 1,  1, 0,
                                      0, 0, 1,   79, 4, 1, 0,  0,  0, 31, 16, 3, 7,  8,  0, 3,  0, 0, 0,  2, 1});
constexpr Patch voice(int a, int fb, std::array<int, 4> ratiosIn, std::array<int, 4> levels,
                      std::array<int, 4> waves, int attack, int decay, int release) {
    Patch p = bass;
    p[Algorithm] = a;
    p[Feedback] = fb;
    p[Transpose] = p[Depth] = 0;
    for (int n = 1; n <= 4; ++n) {
        int k = op(n);
        p[k + Ratio] = ratiosIn[n - 1];
        p[k + Level] = levels[n - 1];
        p[k + Wave] = waves[n - 1];
        p[k + Detune] = 0;
        p[k + Attack] = attack;
        p[k + Decay] = decay;
        p[k + Release] = release;
        p[k + Sustain] = p[k + Tail] = 0;
        p[k + Velocity] = 1;
    }
    return withVariation(p);
}
constexpr Patch keys() {
    auto p = voice(5, 3, {4, 4, 4, 42}, {99, 77, 91, 82}, {1, 1, 1, 2}, 31, 8, 6);
    p[op(4, Decay)] = 15;
    p[op(4, Velocity)] = 5;
    p[op(2, Velocity)] = 3;
    p[op(3, Detune)] = 2;
    return withVariation(p);
}
constexpr Patch pad() {
    auto p = voice(7, 4, {0, 4, 8, 4}, {98, 96, 91, 68}, {1, 2, 1, 1}, 12, 7, 4);
    p[op(1, Detune)] = -2;
    p[op(3, Detune)] = 3;
    p[Depth] = 13;
    p[Tremolo] = 25;
    p[op(2, Am)] = 1;
    return withVariation(p);
}
constexpr Preset presetTable[] = {
    {"1991 Bass", "bass-1991", bass},
    {"Copper Tines", "copper", keys()},
    {"Night Glass", "night", voice(3, 2, {4, 8, 25, 6}, {99, 73, 70, 68}, {1, 1, 2, 1}, 31, 10, 5)},
    {"Soft Current", "current", pad()},
    {"Cable Pluck", "cable", voice(1, 5, {4, 4, 8, 13}, {99, 75, 70, 73}, {1, 1, 1, 5}, 30, 13, 8)},
    {"Sub Station", "sub", voice(6, 1, {0, 0, 4, 4}, {99, 98, 86, 67}, {1, 2, 1, 1}, 31, 8, 9)},
    {"Hollow Reed", "reed", voice(4, 3, {4, 8, 4, 10}, {99, 70, 68, 71}, {1, 1, 2, 1}, 18, 6, 8)},
    {"Pure Sine", "sine", voice(8, 0, {4, 4, 4, 4}, {99, 99, 99, 99}, {1, 1, 1, 1}, 31, 0, 7)}};
constexpr int Presets = sizeof(presetTable) / sizeof(*presetTable);
static_assert(Presets == performance[MorphTo - Original].hi);
inline const char *variationName(int i) {
    return i ? presetTable[i - 1].name : "Custom";
}
constexpr int carriers(int a) {
    return a == 8 ? 15 : a >= 6 ? 7 : a == 5 ? 5 : 1;
}
} // namespace latenightfm
