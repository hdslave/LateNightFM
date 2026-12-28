#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstring>

#define LATENIGHT_VERSION "0.1.4"
namespace latenight {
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
constexpr int Count = Globals + 4 * Fields, Pages = Count / 6;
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
constexpr const Param &spec(int i) {
    return params[i < Globals ? i : Globals + (i - Globals) % Fields];
}
constexpr int field(int i) {
    return i < Globals ? -1 : (i - Globals) % Fields;
}
constexpr const char *pages[] = {"Tone",      "LFO",       "OP1 Pitch", "OP1 EG",    "OP1 Touch",
                                 "OP2 Pitch", "OP2 EG",    "OP2 Touch", "OP3 Pitch", "OP3 EG",
                                 "OP3 Touch", "OP4 Pitch", "OP4 EG",    "OP4 Touch"};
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
inline void format(int i, int v, char *s, size_t n) {
    if (i == Shape)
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
constexpr Patch bass = {2, 7, -12, 78, 0, 2, 2,  25, 0, 7,  50, 0, 99, 0,  1, 0,  0, 0, 31, 9, 0,
                        0, 8, 0,   0,  1, 0, 0,  0,  1, 74, 0,  1, 0,  0,  0, 31, 9, 0, 0,  8, 0,
                        1, 1, 0,   0,  0, 1, 71, 4,  5, -3, 0,  0, 31, 17, 0, 0,  8, 0, 1,  1, 0,
                        0, 0, 1,   79, 4, 1, 0,  0,  0, 31, 16, 3, 7,  8,  0, 3,  0, 0, 0,  2, 1};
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
    return p;
}
constexpr Patch keys() {
    auto p = voice(5, 3, {4, 4, 4, 42}, {99, 77, 91, 82}, {1, 1, 1, 2}, 31, 8, 6);
    p[op(4, Decay)] = 15;
    p[op(4, Velocity)] = 5;
    p[op(2, Velocity)] = 3;
    p[op(3, Detune)] = 2;
    return p;
}
constexpr Patch pad() {
    auto p = voice(7, 4, {0, 4, 8, 4}, {98, 96, 91, 68}, {1, 2, 1, 1}, 12, 7, 4);
    p[op(1, Detune)] = -2;
    p[op(3, Detune)] = 3;
    p[Depth] = 13;
    p[Tremolo] = 25;
    p[op(2, Am)] = 1;
    return p;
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
constexpr int carriers(int a) {
    return a == 8 ? 15 : a >= 6 ? 7 : a == 5 ? 5 : 1;
}
} // namespace latenight
