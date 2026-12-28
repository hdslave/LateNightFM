#pragma once
#include "params.h"
#include <cstdint>

namespace latenightfm {
// One sample per 64 master clocks. Keep the two-sample feedback path independent of the host rate.
constexpr double chipRate = 3579545.0 / 64;
constexpr int tick = 16;
constexpr int floorEg = 1023 * 65536;
constexpr int countVoices = 8;
struct Tables {
    uint16_t wave[8][1024];
    int16_t sine[1025];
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
        for (int i = 0; i <= 1024; ++i)
            sine[i] = int16_t(std::lround(16383 * std::sin(i * 6.283185307179586 / 1024.0)));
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
// Fine attenuation for the parallel modulators and their common operator.
// Units are 1/256 of a level step, interpolated only at voice setup.
inline int responseBias(int i, int velocity) {
    static constexpr int16_t curve[3][9] = {
        {96, 96, 96, 96, 64, 16, 32, 0, 0},
        {128, 160, 160, 96, 128, 96, 96, 160, 192},
        {0, 0, 0, 0, 0, 48, 56, -64, -144}};
    int index = velocity >> 4;
    int f = (velocity & 15) + (velocity == 127);
    const auto &a = curve[i - 1];
    return a[index] + ((a[index + 1] - a[index]) * f) / 16;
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
    int loss, bias;
    void level(const int *p) {
        target = p[Enabled] && p[Level] ? std::clamp(attenuation(p[Level]) * 256 + bias, 0, 127 * 256)
                                        : 128 * 256;
    }
    void prepare(const Tables &t, const int *p, int key, int velocity, int compensation, float note, bool init) {
        table = t.wave[p[Wave] - 1];
        // Rate groups end on C. The key here already includes the patch transpose.
        int code = std::clamp((key - 13) / 3, 0, 31);
        env.rates(t, p, code);
        shift = p[Shift];
        am = p[Am];
        int ls = std::max(0, key - 36);
        bias = (sensitivity(velocity, p[Velocity]) + p[Scaling] * ls * ls / 7000) * 256 + compensation;
        level(p);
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
    void control(const Tables &t, float pm, int amp, bool advance, int brightness = 0) {
        if (advance)
            env.step(t);
        int goal = target;
        if (brightness && target < 128 * 256)
            goal = std::clamp(target - brightness, 0, 128 * 256);
        int gap = goal - tl;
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
// Keep fractional phase through the final two sine operators of algorithm 2.
// The gain moves over a control interval so fast releases have no step at the tick rate.
struct SineGain {
    static_assert(tick == 16, "The sine gain uses four fractional bits");
    int gain = 0, step = 0;
    void control(const Tables &t, const Osc &osc, bool ramp) {
        // At the attenuation floor even one fractional unit would survive the signed shift.
        if (osc.tl == 128 * 256 || (osc.env.phase == Env::Rise && osc.env.eg == floorEg)) {
            gain = step = 0;
            return;
        }
        const int loss = osc.loss;
        const int target = (t.amplitude[loss & 511] * tick) >> std::min(30, loss >> 9);
        if (!ramp)
            gain = target;
        step = (target - gain) / tick;
    }
    int sample(const Tables &t, Osc &osc, uint32_t mod) {
        const uint32_t p = osc.phase + mod;
        osc.phase += osc.increment;
        const unsigned i = p >> 22;
        const int a = t.sine[i], b = t.sine[i + 1];
        const int y = a + (((b - a) * int((p >> 10) & 4095) + 2048) >> 12);
        gain += step;
        // |y| <= 16383 and gain <= 8180 * 16. Keep 18 low bits for phase modulation.
        return y * gain;
    }
};
struct Voice {
    SineGain carrier, modulator;
    bool sinePair = false;
    void updateSineGains(const Tables &t, int a, bool advance) {
        const bool enabled = a == 2 && ops[0].table == t.wave[0] && ops[1].table == t.wave[0];
        if (enabled) {
            carrier.control(t, ops[0], sinePair && advance);
            modulator.control(t, ops[1], sinePair && advance);
        }
        sinePair = enabled;
    }
    Osc ops[4];
    int key = -1, channel = 0, id = -1, velocity = 0, fb1 = 0, fb2 = 0, last = 0, carry = 0, fade = 0;
    uint64_t start = 0, order = 0;
    bool held = false, pedal = false;
    float tuning = 0, pressure = -1;
    float slideFrom = 0, slideRate = 0;
    uint64_t slideStart = 0;
    float slide(uint64_t now) const {
        return slideFrom * std::max(0.f, 1.f - float(now - slideStart) * slideRate);
    }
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
            const int *values = &p[op(i + 1)];
            int bias = comp * 256;
            if (a == 2 && i && values[Velocity])
                bias += responseBias(i, velocity);
            ops[i].prepare(t, values, k, velocity, bias, hz, init);
        }
    }
    // A morph or a level sweep does not invalidate pitch, waveform or velocity scaling.
    void reshape(const Tables &t, const Patch &p, unsigned levels, unsigned rates) {
        int code = std::clamp((key + p[Transpose] - 13) / 3, 0, 31);
        for (unsigned bits = levels | rates; bits; bits &= bits - 1) {
            int i = __builtin_ctz(bits);
            const int *values = &p[op(i + 1)];
            if (levels & (1u << i))
                ops[i].level(values);
            if (rates & (1u << i))
                ops[i].env.rates(t, values, code);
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
        int out;
        if (sinePair && a == 2) {
            const int c = ops[2].sample(t, 0);
            // A modulation unit is 2^21 phase units. The second operator retains 18 extra bits.
            const int b = modulator.sample(t, ops[1], uint32_t(c + d) << 21);
            out = carrier.sample(t, ops[0], uint32_t(b) << 3) >> 18;
        } else {
            const int c = ops[2].sample(t, (a == 2 || a == 3 || a == 8) ? 0 : d >> 1);
            int input = a == 1 || a == 3 ? c >> 1 : a == 2 ? (c + d) >> 1 : a == 6 ? d >> 1 : 0;
            const int b = ops[1].sample(t, input);
            int m = a == 3 ? (b + d) : a == 4 ? (b + c) : a == 6 ? d : (a <= 5 ? b : 0);
            out = ops[0].sample(t, m >> 1);
            if (a >= 5)
                out += c;
            if (a >= 6)
                out += b;
            if (a == 8)
                out += d;
        }
        if (fade)
            out += carry * fade-- / 64;
        last = std::clamp(out, -16384, 16384);
        return out;
    }
};
// In mono modes the current note owns voice zero. Keep displaced keys, including
// their CLAP IDs and expression, until key-up so last-note priority can return to them.
struct HeldKey {
    int key, channel, id, velocity;
    float tuning, pressure;
    uint64_t order;
    bool matches(int ch, int k, int nid) const {
        return (ch < 0 || ch == channel) && (k < 0 || key == k) && (nid < 0 || nid == id);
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
    unsigned dirty = 0, levelDirty = 0, envDirty = 0;
    int solo = 0;
    // The sounding patch is derived once per edit, never once per voice.
    Patch sound = bass;
    unsigned shapeDirty = 0;
    bool expressive = false;
    // One shared reconstruction pole at the chip rate for the bass algorithm.
    static float dampingFor(int algorithm) { return algorithm == 2 ? .68f : 0.f; }
    float damping = 0, tailDecay = 0;
    float channelPressure[16]{};
    bool tie[16]{};
    int portamento[16]{};
    HeldKey held[128]{};
    int stacked = 0, lastKey = -1;
    double rate = 44100, tempo = 120, beat = 0;
    uint64_t hostFrame = 0, beatFrame = 0;
    float syncStep = 0, pitchRate = 0;
    bool playing = false;
    void (*ended)(void *, int, int, int) = nullptr;
    void *user = nullptr;
    void reset() {
        for (auto &v : voices)
            v = Voice{};
        for (int i = 0; i < 16; ++i) {
            bend[i] = wheel[i] = 0;
            pedal[i] = tie[i] = false;
            portamento[i] = -1;
            channelPressure[i] = 0;
        }
        lfo = heldNoise = prev = next = dc = 0;
        seed = 1;
        clock = order = live = until = 0;
        fraction = 0;
        volume = p[Volume];
        damping = dampingFor(p[Algorithm]);
        stacked = 0;
        lastKey = -1;
        tempo = 120;
        playing = false;
        hostFrame = beatFrame = 0;
        beat = 0;
        sound = p;
        dirty = shapeDirty = 15;
        updateMotion();
        preparePatch();
        dirty = levelDirty = envDirty = 0;
        solo = 0;
    }
    void setup(double sampleRate) {
        rate = sampleRate;
        tailDecay = float(std::exp(-1000. / rate));
        t.init();
        step = chipRate / rate;
        reset();
    }
    void updateMotion() {
        expressive = p[Pressure] || p[WheelTone] || p[LfoTone];
        pitchRate = float(1000. / (pitchMs(p[PitchTime]) * chipRate));
        syncStep = float(tempo * cyclesPerBeat[p[Sync]] * (tick / (60. * chipRate)));
    }
    // Consume beat anchors at transport changes, not every host buffer. This keeps
    // the phase on the FM clock through arbitrary buffer splits and PPQ rounding.
    double position(uint32_t offset) const {
        return playing ? beat + double(hostFrame + offset - beatFrame) * tempo / (60. * rate) : beat;
    }
    void alignLfo(uint32_t offset) {
        if (p[LfoReset] == 2 && playing && p[Sync]) {
            double cycles = position(offset) * cyclesPerBeat[p[Sync]];
            lfo = float(cycles - std::floor(cycles));
        }
    }
    void transport(double bpm, bool running, bool haveBeat, double ppq, uint32_t offset) {
        if (!std::isfinite(bpm) || bpm <= 0)
            bpm = tempo;
        bpm = std::clamp(bpm, 1., 1000.);
        double expected = position(offset);
        bool seek = running && haveBeat && std::abs(ppq - expected) > 1. / 64.;
        if (playing == running && !seek && bpm == tempo)
            return;
        beat = haveBeat ? ppq : expected;
        beatFrame = hostFrame + offset;
        playing = running;
        tempo = bpm;
        updateMotion();
        alignLfo(offset);
    }
    void preparePatch() {
        for (int n = 1; n <= 4; ++n) {
            unsigned bit = 1u << (n - 1);
            if (!(shapeDirty & bit))
                continue;
            int base = op(n);
            int offset = n == 1 ? p[Body] : n == 2 ? p[Bite] : n == 4 ? p[Bite] / 2 : 0;
            for (int j = 0; j < 6; ++j) {
                const int i = base + blendFields[j];
                int value = p[i];
                if (p[Morph]) {
                    int b = p[MorphTo] ? presetTable[p[MorphTo] - 1].data[i] : p[bField(n, j)];
                    value = (value * (100 - p[Morph]) + b * p[Morph] + 50) / 100;
                }
                if (!j)
                    value = std::clamp(value + offset, 0, 99);
                if (n >= 3 && blendFields[j] == Decay)
                    value = std::clamp(value - p[EdgeDecay], 0, 31);
                if (sound[i] != value) {
                    sound[i] = value;
                    (j ? envDirty : levelDirty) |= bit;
                }
            }
            int velocity = std::clamp(p[base + Velocity] + (n == 1 ? 0 : p[Touch]), 0, 7);
            if (sound[base + Velocity] != velocity) {
                sound[base + Velocity] = velocity;
                dirty |= bit;
            }
        }
        shapeDirty = 0;
    }
    void notify(int ch, int k, int id) {
        if (ended && id >= 0)
            ended(user, ch, k, id);
    }
    void endAll() {
        while (stacked) {
            const auto &h = held[--stacked];
            notify(h.channel, h.key, h.id);
        }
        for (auto &v : voices)
            if (v.key >= 0)
                finish(v);
        prev = next = dc = 0;
        lastKey = -1;
    }
    void change(int i, int value, uint32_t offset = 0) {
        if (p[i] == value)
            return;
        if (i == Algorithm)
            damping = dampingFor(value);
        if (i == Mode)
            endAll();
        p[i] = sound[i] = value;
        if (i == Algorithm || i == Transpose)
            dirty = 15;
        else if (i >= Globals && i < Original) {
            unsigned bit = 1u << ((i - Globals) / Fields);
            int f = field(i);
            if (f == Level || f == Enabled)
                levelDirty |= bit;
            else if ((f >= Attack && f <= Release) || f == RateScale)
                envDirty |= bit;
            else
                dirty |= bit;
            if (p[Morph] || p[Body] || p[Bite] || p[EdgeDecay] || p[Touch])
                shapeDirty |= bit;
        } else if (i >= Variation) {
            if (p[Morph] && !p[MorphTo])
                shapeDirty |= 1u << ((i - Variation) / 6);
        } else if (i >= Original) {
            if (i <= Touch) {
                constexpr unsigned affected[] = {1, 10, 12, 14};
                shapeDirty |= affected[i - Body];
            } else if (i == Morph || i == MorphTo) {
                if (i == Morph || p[Morph])
                    shapeDirty = 15;
            } else {
                updateMotion();
                if (i == Sync || i == LfoReset)
                    alignLfo(offset);
            }
        }
        if (!live)
            volume = p[Volume];
    }
    void finish(Voice &v, bool natural = false) {
        notify(v.channel, v.key, v.id);
        v.key = -1;
        if (live && --live == 1) {
            for (int i = 0; i < countVoices; ++i)
                if (voices[i].key >= 0) {
                    solo = i;
                    break;
                }
        }
        // A fast release may end while the DC blocker still holds a substantial offset.
        if (!live && (!natural || std::abs(next) < .0001f))
            prev = next = dc = 0;
    }
    void rollNoise() {
        seed = seed * 1664525u + 1013904223u;
        heldNoise = float(seed >> 8) / 8388608.f - 1;
    }
    void startLfo(uint32_t offset) {
        if (live && p[LfoReset] != 1)
            return;
        // Begin the bass triangle on its rising slope. Key and song reset keep phase zero.
        const bool bassPhrase = !p[Sync] && !p[LfoReset] && p[Algorithm] == 2 && p[Shape] == 2;
        lfo = bassPhrase ? .36f : 0.f;
        alignLfo(offset);
        if (p[Shape] == 3 && (p[Sync] || p[LfoReset] || p[LfoTone]))
            rollNoise();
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
        if (!p[Delay])
            return oscillator();
        return oscillator() * std::min(1.f, float(clock - v.start) / (1 + float(p[Delay] * p[Delay] * 25)));
    }
    float pitch(const Voice &v, float mod) const {
        float depth = p[Depth] + p[Wheel] * wheel[v.channel];
        float semi = bend[v.channel] * p[Bend] + v.tuning + p[Tune] * .01f + mod * depth * .0075f;
        if (p[PitchEnv])
            semi += p[PitchEnv] * std::max(0.f, 1.f - float(clock - v.start) * pitchRate);
        if (v.slideFrom)
            semi += v.slide(clock);
        return t.ratio(semi);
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
    void expression(int ch, int k, int id, float value, bool pressure) {
        for (int i = 0; i < stacked; ++i)
            if (held[i].matches(ch, k, id))
                (pressure ? held[i].pressure : held[i].tuning) = value;
        for (auto &v : voices)
            if (v.matches(ch, k, id)) {
                if (pressure)
                    v.pressure = value;
                else
                    tune(v, value);
            }
    }
    void resetControllers(int ch) {
        sustain(ch, false);
        bend[ch] = wheel[ch] = channelPressure[ch] = 0;
        tie[ch] = false;
        portamento[ch] = -1;
        for (auto &v : voices)
            if (v.matches(ch, -1, -1))
                v.pressure = -1;
        for (int i = 0; i < stacked; ++i)
            if (held[i].channel == ch)
                held[i].pressure = -1;
    }
    int routed(int route, int i, int depth) const {
        if (route == 0)
            return i == 1 ? depth : i == 3 ? depth / 2 : 0;
        if (route == 1)
            return (carriers(p[Algorithm]) & (1 << i)) ? 0 : depth;
        return (route == 6 || route == i + 2) ? depth : 0;
    }
    void control(Voice &v, bool advance, bool carry = false) {
        float mod = modulation(v);
        float pm = pitch(v, mod);
        int am = int((1 - mod) * p[Tremolo] * 5.f);
        if (!expressive) {
            for (auto &o : v.ops)
                o.control(t, pm, am, advance);
        } else {
            float press = v.pressure >= 0 ? v.pressure : channelPressure[v.channel];
            int fm = int((p[Pressure] * press + p[WheelTone] * wheel[v.channel]) * 256);
            int lfoFm = int(mod * p[LfoTone] * 256);
            for (int i = 0; i < 4; ++i) {
                int level = routed(p[ExpressionRoute], i, fm) + routed(p[LfoRoute], i, lfoFm);
                v.ops[i].control(t, pm, am, advance, level);
            }
        }
        // A tied note can change pitch between control ticks. Leave its ramp in flight.
        if (!carry)
            v.updateSineGains(t, p[Algorithm], advance);
    }
    void removeHeld(int index, bool sendEnd) {
        auto &h = held[index];
        if (sendEnd)
            notify(h.channel, h.key, h.id);
        --stacked;
        for (int i = index; i < stacked; ++i)
            held[i] = held[i + 1];
    }
    void monoNote(const HeldKey &note, uint32_t offset, bool returning = false, bool repressed = false) {
        Voice &v = voices[0];
        const bool overlap =
            v.key >= 0 && v.held && (v.key != note.key || v.channel != note.channel || v.id != note.id);
        const int source = returning ? -1 : portamento[note.channel];
        const bool carry =
            overlap && live && !repressed && (p[Mode] == 2 || tie[note.channel] || source >= 0) && !p[Retrigger];
        if (!returning)
            portamento[note.channel] = -1;
        float from = source >= 0 ? float(source) : v.key >= 0 ? v.key + v.slide(clock) : float(lastKey);
        if (overlap && !returning) {
            if (stacked == 128)
                removeHeld(0, true);
            held[stacked++] = {v.key, v.channel, v.id, v.velocity, v.tuning, v.pressure, v.order};
        } else if (v.key >= 0)
            notify(v.channel, v.key, v.id);
        if (!carry) {
            const int cut = live ? v.last : 0;
            v.carry = v.last = cut;
            v.fade = cut ? 64 : 0;
            v.fb1 = v.fb2 = 0;
            v.start = clock;
        }
        startLfo(offset);
        if (!live) {
            volume = p[Volume];
            fraction = 0;
            until = 0;
            solo = 0;
            live = 1;
        }
        // MPC ties carry the envelope but change pitch immediately. CC84 alone is a slide.
        const bool slide =
            p[Glide] && from >= 0 && !tie[note.channel] && (overlap || p[Mode] == 1 || source >= 0);
        v.slideStart = clock;
        v.slideFrom = slide ? from - note.key : 0;
        v.slideRate = slide ? float(1000. / (chipRate * glideMs(p[Glide]))) : 0;
        lastKey = v.key = note.key;
        v.channel = note.channel;
        v.id = note.id;
        v.velocity = note.velocity;
        v.pressure = note.pressure;
        v.tuning = note.tuning;
        v.held = true;
        v.pedal = false;
        v.order = note.order;
        v.configure(t, sound, !carry);
        control(v, false, carry);
    }
    void on(int ch, int k, int id, int vel, uint64_t frameStart, uint32_t offset) {
        if (k < 0 || k > 127 || ch < 0 || ch > 15)
            return;
        if (shapeDirty)
            preparePatch();
        if (p[Mode]) {
            auto &v = voices[0];
            if (v.held && v.matches(ch, k, id) && id == v.id && v.order > frameStart && v.velocity > vel)
                return;
            bool repressed = false;
            for (int i = stacked - 1; i >= 0; --i)
                if (held[i].channel == ch && held[i].key == k && held[i].id == id) {
                    if (held[i].order > frameStart && held[i].velocity > vel)
                        return;
                    removeHeld(i, true);
                    repressed = true;
                    break;
                }
            monoNote({k, ch, id, vel, 0, -1, ++order}, offset, false, repressed);
            return;
        }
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
        // Replacing a slot keeps the mixer running. Retiring the last voice
        // here would clear the DC and interpolation history mid-waveform.
        startLfo(offset);
        if (v.key >= 0) {
            notify(v.channel, v.key, v.id);
            // At high host rates a new phrase may still be waiting for its first FM sample.
            if (live == 1 && v.start == clock && !until)
                fraction = 0;
        } else {
            if (!live) {
                solo = int(best - voices);
                until = 0;
                fraction = 0;
                volume = p[Volume];
            }
            ++live;
        }
        v.pressure = -1;
        v.slideFrom = 0;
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
        v.configure(t, sound, true);
        control(v, false);
    }
    void off(int ch, int k, int id, bool choke, uint32_t offset) {
        if (!live && choke && k < 0)
            prev = next = dc = 0;
        if (p[Mode]) {
            for (int i = stacked - 1; i >= 0; --i)
                if (held[i].matches(ch, k, id))
                    removeHeld(i, true);
            if (voices[0].matches(ch, k, id) && stacked) {
                if (shapeDirty)
                    preparePatch();
                monoNote(held[--stacked], offset, true);
                return;
            }
            if (choke && (ch < 0 || voices[0].channel == ch))
                lastKey = -1;
        }
        for (auto &v : voices)
            if (v.matches(ch, k, id)) {
                if (choke || !live)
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
            if (shapeDirty)
                preparePatch();
            lfo += p[Sync] ? syncStep : t.speed[p[Speed]];
            if (lfo >= 1) {
                lfo -= 1;
                rollNoise();
            }
            for (auto &v : voices)
                if (v.key >= 0) {
                    if (dirty)
                        v.configure(t, sound, false, dirty);
                    if (levelDirty | envDirty)
                        v.reshape(t, sound, levelDirty & ~dirty, envDirty & ~dirty);
                    control(v, v.start != clock);
                    if (v.silent(carriers(p[Algorithm]))) {
                        if (stacked && v.held) {
                            // Sleep a decayed mono voice but retain its identity for key-up.
                            live = 0;
                            prev = next = dc = 0;
                        } else
                            finish(v, true);
                    }
                }
            dirty = levelDirty = envDirty = 0;
        }
        --until;
        ++clock;
        int sum = 0;
        if (live == 1)
            sum = voices[solo].sample(t, p[Algorithm], p[Feedback]);
        else if (live)
            for (auto &v : voices)
                if (v.key >= 0)
                    sum += v.sample(t, p[Algorithm], p[Feedback]);
        volume += (p[Volume] - volume) * .004f;
        // Short reconstruction filter and DC rejection for the asymmetric waves.
        float raw = sum * volume * (.0038f / 8192);
        // The measured fundamental rolls off relative to H2 below about 23 Hz.
        dc += .00254f * (raw - dc);
        prev = next;
        const float input = raw - dc;
        next = input + damping * (prev - input);
    }
    bool sounding() const { return live || next != 0; }
    static float limit(float y) {
        float a = std::abs(y);
        return a <= .8f ? y : std::copysign(.8f + .19f * (a - .8f) / (a - .61f), y);
    }
    float render() {
        if (!live) {
            if (next == 0)
                return 0;
            // Drain the residual without running operators or carrying a stale DC value
            // into a new note. Explicit choke and reset still silence immediately.
            next = std::abs(next) < .00001f ? 0.f : next * tailDecay;
            prev = next;
            dc = -next;
            return limit(next);
        }
        fraction += step;
        while (fraction >= 1) {
            advance();
            fraction -= 1;
        }
        float y = prev + (next - prev) * float(fraction);
        return limit(y);
    }
};
} // namespace latenightfm
