#pragma once
#include "params.h"
#include <cstdint>

namespace latenight {
// One sample per 64 master clocks. Keep the two-sample feedback path independent of the host rate.
constexpr double chipRate = 3579545.0 / 64;
constexpr int tick = 16;
constexpr int floorEg = 1023 * 65536;
constexpr int countVoices = 8;
struct Tables {
    uint16_t wave[8][1024];
    int16_t amplitude[512];
    int delta[64];
    float pitch[128 * 2 + 1];
    float speed[100];
    void init() {
        for (int w = 0; w < 8; ++w)
            for (int i = 0; i < 1024; ++i) {
                int k = w >= 4 ? (i * 2) & 1023 : i;
                double s = std::sin((k + .5) * 6.283185307179586 / 1024.0);
                if (w >= 6)
                    s = std::abs(s);
                if (w & 1)
                    s *= std::abs(s);
                if (w >= 2 && i >= 512)
                    s = 0;
                const int loss = s == 0 ? 4096 : int(-256 * std::log2(std::abs(s)) + .5);
                wave[w][i] = uint16_t((loss << 1) | (s < 0));
            }
        for (int i = 0; i < 256; ++i) {
            int level = int(1024 * std::exp2((255 - i) / 256.0) + .5) * 4;
            amplitude[2 * i] = int16_t(level);
            amplitude[2 * i + 1] = int16_t(~level);
        }
        delta[0] = 0;
        for (int i = 1; i <= 63; ++i) {
            // Average the four fractional rate patterns on a 16-sample grid.
            double inc = std::min(8., (.5 + .125 * (i & 3)) * std::exp2((i >> 2) - 11));
            delta[i] = int(inc * tick * 65536 / 3 + .5);
        }
        for (int i = 0; i <= 256; ++i)
            pitch[i] = float(std::exp2((i - 128) / 12.0));
        // Interpolate LFO register landmarks, then convert octave and mantissa to cycles per tick.
        // Speed 25 maps to 191, about 3.31 Hz. Keep clock conversion out of the audio loop.
        constexpr int rates[][2] = {{0, 0},    {1, 31},   {2, 74},   {3, 89},   {4, 106},  {5, 114},  {6, 125},
                                    {8, 138},  {10, 148}, {15, 167}, {20, 181}, {25, 191}, {30, 200}, {35, 207},
                                    {40, 213}, {45, 219}, {50, 223}, {55, 228}, {60, 232}, {65, 236}, {70, 239},
                                    {75, 242}, {80, 246}, {90, 251}, {99, 255}};
        for (int i = 0, j = 1; i <= 99; ++i) {
            if (i > rates[j][0])
                ++j;
            const auto [x, a] = rates[j - 1];
            const auto [y, b] = rates[j];
            const int reg = a + ((i - x) * (b - a) + (y - x) / 2) / (y - x);
            speed[i] = std::ldexp(float((16 + (reg & 15)) * tick), (reg >> 4) - 30);
        }
    }
    float ratio(float semi) const {
        float x = std::clamp(semi + 128.f, 0.f, 255.f);
        int i = int(x);
        return pitch[i] + (pitch[i + 1] - pitch[i]) * (x - i);
    }
};
inline int attenuation(int level) {
    constexpr int low[] = {127, 122, 118, 114, 110, 107, 104, 102, 100, 98,
                           96,  94,  92,  90,  88,  86,  85,  84,  82,  81};
    return level < 20 ? low[level] : 99 - level;
}
inline int sensitivity(int v, int k) {
    if (!k)
        return 0;
    // Endpoints and intermediate measurements. Interpolate in velocity, then in sensitivity.
    constexpr int points[][3] = {{18, 40, 84}, {15, 32, 65}, {14, 27, 53}, {12, 23, 45}, {12, 21, 39},
                                 {11, 18, 33}, {10, 16, 29}, {10, 15, 25}, {9, 13, 21},  {9, 12, 18},
                                 {8, 10, 14},  {8, 9, 11},   {7, 7, 8},    {7, 6, 6},    {7, 6, 4},
                                 {6, 5, 2},    {6, 4, 0}};
    int i = v >> 3, f = (v & 7) + (v == 127);
    int j = k <= 3 ? 0 : 1, span = j ? 4 : 2, mix = k - (j ? 3 : 1);
    auto scale = [&](int row) { return points[row][j] * (span - mix) + points[row][j + 1] * mix; };
    return (scale(i) * (8 - f) + scale(i + 1) * f + span * 4) / (span * 8);
}
struct Env {
    enum Phase { Rise, Fall, Hold, Off } phase;
    int eg, d1, d2, rel, knee, ar;
    void rates(const Tables &t, const int *p, int code) {
        // Rate scale 1 advances one rate step per octave for all operators.
        int scale = code >> (3 - p[RateScale]);
        auto index = [&](int r) { return r ? std::min(63, r * 2 + scale) : 0; };
        ar = index(p[Attack]);
        d1 = t.delta[index(p[Decay])];
        d2 = t.delta[index(p[Tail])];
        rel = t.delta[std::min(63, p[Release] * 4 + 2 + scale)];
        knee = (p[Sustain] ? 15 - p[Sustain] : 31) * 32 * 65536;
    }
    void start() {
        eg = ar >= 62 ? 0 : floorEg;
        phase = eg ? Rise : Fall;
    }
    void step(const Tables &t) {
        if (phase == Rise) {
            if (!ar)
                return;
            // Chip-style attack is exponential in attenuation, linear decays are in dB.
            int steps = t.delta[ar];
            int n = steps >> 16;
            for (int i = 0; i < n && eg > 0; ++i)
                eg -= (eg >> 4) + 65536;
            eg -= int((int64_t((eg >> 4) + 65536) * (steps & 65535)) >> 16);
            if (eg <= 0 || ar >= 62) {
                eg = 0;
                phase = Fall;
            }
        } else {
            if (phase == Fall && eg >= knee)
                phase = Hold;
            eg = std::min(floorEg, eg + (phase == Off ? rel : (phase == Fall ? d1 : d2)));
        }
    }
};
struct Osc {
    uint32_t phase, increment;
    const uint16_t *table;
    Env env;
    float hzStep;
    int tl, target, shift, am;
    bool fixed;
    int loss;
    void prepare(const Tables &t, const int *p, int key, int velocity, int compensation, float note, bool init) {
        table = t.wave[p[Wave] - 1];
        // Rate groups end on C. The key here already includes the patch transpose.
        int code = std::clamp((key - 13) / 3, 0, 31);
        env.rates(t, p, code);
        shift = p[Shift];
        am = p[Am];
        int ls = std::max(0, key - 36);
        int a = attenuation(p[Level]) + sensitivity(velocity, p[Velocity]) + compensation +
                int(p[Scaling] * ls * ls / 7000);
        target = (p[Enabled] && p[Level] ? std::min(127, a) : 128) * 256;
        fixed = p[Fixed] != 0;
        double hz = fixed ? fixedHz(p[Ratio], p[Fine], p[Range]) : note * multiplier(p[Ratio], p[Fine]);
        // Offset in phase increments, with stronger beating in the upper octaves.
        constexpr int offset[] = {2,  2,  3,  3,  3,  4,  4,  5,  5,  6,  6,  7,  8,  8,  9,  10,
                                  11, 12, 13, 14, 16, 17, 19, 20, 22, 24, 26, 28, 31, 33, 36, 39};
        hz += p[Detune] * offset[code] * (chipRate / (4 * 1048576));
        hzStep = float(std::max(0., hz) * (4294967296.0 / chipRate));
        if (init) {
            phase = 0;
            tl = target;
            env.start();
        }
    }
    void control(const Tables &t, float pm, int amp, bool advance) {
        if (advance)
            env.step(t);
        int gap = target - tl;
        tl += std::abs(gap) < 16 ? gap : gap / 16;
        loss = 2 * ((tl >> 3) + (env.eg >> (14 + (env.phase == Env::Off ? 0 : shift))) + amp * am);
        setPitch(pm);
    }
    void setPitch(float pm) {
        // Keep modulo phase defined even for extreme ratios above the internal sample rate.
        double d = double(hzStep) * (fixed ? 1 : pm);
        // A 20-bit phase step reproduces the small pitch offsets on low notes.
        increment = (d < 4294967295. ? uint32_t(d) : uint32_t(uint64_t(d))) & 0xfffff000u;
    }
    inline int sample(const Tables &t, int mod) {
        unsigned addr = ((phase >> 22) + unsigned(mod)) & 1023;
        phase += increment;
        // The complement plus a low-bit correction rounds negative samples toward zero.
        int word = table[addr] + loss;
        return (t.amplitude[word & 511] >> std::min(30, word >> 9)) + (word & 1);
    }
};
struct Voice {
    Osc ops[4];
    int key = -1, channel = 0, id = -1, velocity = 0, fb1 = 0, fb2 = 0, last = 0, carry = 0, fade = 0;
    uint64_t start = 0, order = 0;
    bool held = false, pedal = false;
    float tuning = 0;
    bool matches(int ch, int k, int nid) const {
        return key >= 0 && (ch < 0 || ch == channel) && (k < 0 || k == key) && (nid < 0 || nid == id);
    }
    void configure(const Tables &t, const Patch &p, bool init, unsigned mask = 15) {
        int k = key + p[Transpose], a = p[Algorithm];
        float hz = 440 * t.ratio(float(k - 69));
        for (int i = 0; i < 4; ++i) {
            if (!(mask & (1u << i)))
                continue;
            int comp = (carriers(a) & (1 << i)) ? (a == 8 ? 16 : a >= 6 ? 13 : a == 5 ? 8 : 0) : 0;
            ops[i].prepare(t, &p[op(i + 1)], k, velocity, comp, hz, init);
        }
    }
    void release() {
        held = pedal = false;
        for (auto &o : ops) {
            if (o.env.phase != Env::Off)
                o.env.eg >>= o.shift;
            o.env.phase = Env::Off;
        }
    }
    bool silent(int mask) const {
        for (int i = 0; i < 4; ++i)
            if (mask & (1 << i)) {
                const auto &e = ops[i].env;
                if (e.phase == Env::Rise || e.eg < floorEg || (ops[i].shift && e.phase != Env::Off))
                    return false;
            }
        return true;
    }
    inline int sample(const Tables &t, int a, int feedback) {
        const int d = ops[3].sample(t, feedback ? (fb1 + fb2) >> (10 - feedback) : 0);
        fb2 = fb1;
        fb1 = d;
        const int c = ops[2].sample(t, (a == 2 || a == 3 || a == 8) ? 0 : d >> 1);
        const int b = ops[1].sample(t, a == 1 || a == 3 ? c >> 1 : a == 2 ? (c + d) >> 1 : a == 6 ? d >> 1 : 0);
        int m = a == 3 ? (b + d) : a == 4 ? (b + c) : a == 6 ? d : (a <= 5 ? b : 0);
        int out = ops[0].sample(t, m >> 1);
        if (a >= 5)
            out += c;
        if (a >= 6)
            out += b;
        if (a == 8)
            out += d;
        if (fade)
            out += carry * fade-- / 64;
        last = std::clamp(out, -16384, 16384);
        return out;
    }
};
struct Engine {
    Patch p = bass;
    Voice voices[countVoices];
    Tables t;
    float bend[16]{}, wheel[16]{};
    bool pedal[16]{};
    // FM time can stand still for several host frames. Use arrival order for
    // stealing and host event boundaries for same-frame velocity arbitration.
    uint64_t clock = 0, order = 0;
    double fraction = 0, step = 1;
    float lfo = 0, heldNoise = 0, prev = 0, next = 0, dc = 0, volume = 0;
    uint32_t seed = 1;
    int until = 0, live = 0;
    unsigned dirty = 0;
    void (*ended)(void *, const Voice &) = nullptr;
    void *user = nullptr;
    void reset() {
        for (auto &v : voices)
            v = Voice{};
        for (int i = 0; i < 16; ++i) {
            bend[i] = wheel[i] = 0;
            pedal[i] = false;
        }
        lfo = heldNoise = prev = next = dc = 0;
        seed = 1;
        clock = order = live = until = 0;
        fraction = 0;
        volume = p[Volume];
        dirty = 0;
    }
    void setup(double rate) {
        t.init();
        step = chipRate / rate;
        reset();
    }
    void change(int i, int value) {
        if (p[i] == value)
            return;
        p[i] = value;
        // Operator edits only invalidate that operator. Routing and key changes affect all four.
        if (i == Algorithm || i == Transpose)
            dirty = 15;
        else if (i >= Globals)
            dirty |= 1u << ((i - Globals) / Fields);
        if (!live)
            volume = p[Volume];
    }
    void finish(Voice &v) {
        if (ended)
            ended(user, v);
        v.key = -1;
        if (--live == 0) {
            prev = next = dc = 0;
        }
    }
    float oscillator() const {
        switch (p[Shape]) {
        case 0:
            return 1 - 2 * lfo;
        case 1:
            return lfo < .5f ? 1 : -1;
        case 2:
            return 1 - 4 * std::abs(lfo - .5f);
        default:
            return heldNoise;
        }
    }
    float modulation(const Voice &v) const {
        float factor = std::min(1.f, float(clock - v.start) / (1 + float(p[Delay] * p[Delay] * 25)));
        if (!p[Delay])
            factor = 1;
        return oscillator() * factor;
    }
    float pitch(const Voice &v, float mod) const {
        float depth = p[Depth] + p[Wheel] * wheel[v.channel];
        return t.ratio(bend[v.channel] * p[Bend] + v.tuning + p[Tune] * .01f + mod * depth * .0075f);
    }
    void tune(Voice &v, float semitones) {
        if (v.tuning == semitones)
            return;
        v.tuning = semitones;
        // Apply note expression before the next sample without moving any envelope or level ramp.
        float pm = pitch(v, modulation(v));
        for (auto &o : v.ops)
            o.setPitch(pm);
    }
    void control(Voice &v, bool advance) {
        float mod = modulation(v);
        float pm = pitch(v, mod);
        int am = int((1 - mod) * p[Tremolo] * 5.f);
        for (auto &o : v.ops)
            o.control(t, pm, am, advance);
    }
    void on(int ch, int k, int id, int vel, uint64_t frameStart) {
        if (k < 0 || k > 127 || ch < 0 || ch > 15)
            return;
        // Reuse a free slot first, then a release tail, a sustained note, or a held key.
        const auto rank = [](const Voice &v) { return v.held ? 2 : v.pedal ? 1 : 0; };
        Voice *best = nullptr;
        for (auto &v : voices) {
            if (v.matches(ch, k, id) && (id >= 0 || v.id < 0)) {
                if (v.order > frameStart && v.held && v.velocity > vel)
                    return;
                best = &v;
                break;
            }
            if (!best || (best->key >= 0 && (v.key < 0 || rank(v) < rank(*best) ||
                                             (rank(v) == rank(*best) && v.order < best->order))))
                best = &v;
        }
        auto &v = *best;
        int cut = v.key < 0 ? 0 : v.last;
        if (v.key >= 0)
            finish(v);
        if (!live) {
            lfo = 0;
            until = 0;
            fraction = 0;
            volume = p[Volume];
        }
        ++live;
        v.carry = cut;
        v.fade = cut ? 64 : 0;
        v.last = cut;
        v.tuning = 0;
        v.held = true;
        v.pedal = false;
        v.key = k;
        v.channel = ch;
        v.id = id;
        v.velocity = vel;
        v.start = clock;
        v.order = ++order;
        v.fb1 = v.fb2 = 0;
        v.configure(t, p, true);
        control(v, false);
    }
    void off(int ch, int k, int id, bool choke) {
        for (auto &v : voices)
            if (v.matches(ch, k, id)) {
                if (choke)
                    finish(v);
                else if (v.held) {
                    v.held = false;
                    if (pedal[v.channel])
                        v.pedal = true;
                    else
                        v.release();
                }
            }
    }
    void sustain(int ch, bool value) {
        pedal[ch] = value;
        if (!value)
            for (auto &v : voices)
                if (v.matches(ch, -1, -1) && v.pedal)
                    v.release();
    }
    void advance() {
        if (!until) {
            until = tick;
            lfo += t.speed[p[Speed]];
            if (lfo >= 1) {
                lfo -= 1;
                seed = seed * 1664525u + 1013904223u;
                heldNoise = float(seed >> 8) / 8388608.f - 1;
            }
            for (auto &v : voices)
                if (v.key >= 0) {
                    if (dirty)
                        v.configure(t, p, false, dirty);
                    control(v, v.start != clock);
                    if (v.silent(carriers(p[Algorithm])))
                        finish(v);
                }
            dirty = 0;
        }
        --until;
        ++clock;
        int sum = 0;
        for (auto &v : voices)
            if (v.key >= 0)
                sum += v.sample(t, p[Algorithm], p[Feedback]);
        volume += (p[Volume] - volume) * .004f;
        // Short reconstruction filter and DC rejection for the asymmetric waves.
        float raw = sum * volume * (.0038f / 8192);
        // The measured fundamental rolls off relative to H2 below about 23 Hz.
        dc += .00254f * (raw - dc);
        prev = next;
        next = raw - dc;
    }
    float render() {
        if (!live)
            return 0;
        fraction += step;
        while (fraction >= 1) {
            advance();
            fraction -= 1;
        }
        float y = prev + (next - prev) * float(fraction);
        float a = std::abs(y);
        if (a > .8f)
            y = std::copysign(.8f + .19f * (a - .8f) / (a - .61f), y);
        return y;
    }
};
} // namespace latenight
