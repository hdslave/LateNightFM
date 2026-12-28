#include <clap/clap.h>
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <cstdint>
#include <cstring>
#include <cmath>
#include <dlfcn.h>
#include <string>
#include <vector>
#include <utility>
#include <algorithm>
#include <chrono>
#include "params.h"
#include "wav.h"
#include "png.h"
#ifdef SP16
#include <sixteen/screen.h>
#include <sixteen/screen-v1.h>
#elif defined(MPC)
#include "sample_screen.h"
#endif
using namespace latenightfm;
using Stereo = std::vector<float>;
struct Events {
    struct Any {
        union {
            clap_event_header header;
            clap_event_param_value param;
            clap_event_note note;
            clap_event_note_expression_t expression;
            clap_event_transport_t transport;
            clap_event_midi midi;
        };
    };
    std::vector<Any> list;
    clap_input_events in{
        this,
        [](const clap_input_events *e) { return (uint32_t)static_cast<const Events *>(e->ctx)->list.size(); },
        [](const clap_input_events *e, uint32_t i) {
            return &static_cast<const Events *>(e->ctx)->list[i].header;
        }};
    void param(uint32_t time, clap_id id, double value) {
        Any a{};
        a.param = {{sizeof(clap_event_param_value), time, CLAP_CORE_EVENT_SPACE_ID, CLAP_EVENT_PARAM_VALUE, 0},
                   id,
                   nullptr,
                   -1,
                   -1,
                   -1,
                   -1,
                   value};
        list.push_back(a);
    }
    void note(uint32_t time, uint16_t type, int16_t key, double velocity, int32_t id = -1, int16_t channel = 0) {
        Any a{};
        a.note = {
            {sizeof(clap_event_note), time, CLAP_CORE_EVENT_SPACE_ID, type, 0}, id, 0, channel, key, velocity};
        list.push_back(a);
    }
    void tune(uint32_t time, int16_t key, int32_t id, int16_t channel, double semitones) {
        Any a{};
        a.expression = {
            {sizeof(clap_event_note_expression_t), time, CLAP_CORE_EVENT_SPACE_ID, CLAP_EVENT_NOTE_EXPRESSION, 0},
            CLAP_NOTE_EXPRESSION_TUNING,
            id,
            0,
            channel,
            key,
            semitones};
        list.push_back(a);
    }
    void pressure(uint32_t time, int key, int id, int ch, double level) {
        tune(time, key, id, ch, level);
        list.back().expression.expression_id = CLAP_NOTE_EXPRESSION_PRESSURE;
    }
    void tempo(uint32_t time, double bpm, double beat = 0) {
        Any a{};
        a.transport.header = {sizeof(clap_event_transport_t), time, 0, CLAP_EVENT_TRANSPORT, 0};
        a.transport.flags =
            CLAP_TRANSPORT_HAS_TEMPO | CLAP_TRANSPORT_IS_PLAYING | CLAP_TRANSPORT_HAS_BEATS_TIMELINE;
        a.transport.tempo = bpm;
        a.transport.song_pos_beats = clap_beattime(beat * CLAP_BEATTIME_FACTOR);
        list.push_back(a);
    }
    void midi(uint32_t time, uint8_t status, uint8_t d1, uint8_t d2) {
        Any a{};
        a.midi.header = {sizeof(clap_event_midi), time, CLAP_CORE_EVENT_SPACE_ID, CLAP_EVENT_MIDI, 0};
        a.midi.port_index = 0, a.midi.data[0] = status, a.midi.data[1] = d1, a.midi.data[2] = d2;
        list.push_back(a);
    }
    void sort() {
        std::stable_sort(list.begin(), list.end(),
                         [](const Any &a, const Any &b) { return a.header.time < b.header.time; });
    }
};
struct Stream {
    std::vector<uint8_t> bytes;
    size_t pos = 0;
    clap_ostream_t out{this, [](const clap_ostream_t *st, const void *d, uint64_t n) -> int64_t {
                           auto &b = static_cast<Stream *>(st->ctx)->bytes;
                           auto *src = static_cast<const uint8_t *>(d);
                           n = std::min<uint64_t>(n, 7);
                           b.insert(b.end(), src, src + n);
                           return n;
                       }};
    clap_istream_t in{this, [](const clap_istream_t *st, void *d, uint64_t n) -> int64_t {
                          auto &s = *static_cast<Stream *>(st->ctx);
                          n = std::min<uint64_t>({n, 5, s.bytes.size() - s.pos});
                          std::memcpy(d, s.bytes.data() + s.pos, n);
                          s.pos += n;
                          return n;
                      }};
};
static uint64_t hashAudio(const Stereo &s) {
    uint64_t h = 14695981039346656037ull;
    for (float f : s) {
        uint32_t u;
        std::memcpy(&u, &f, 4);
        h = (h ^ u) * 1099511628211ull;
    }
    return h;
}
static bool reject = false;
static std::vector<int> *endedNotes = nullptr;
static std::vector<int> sent;
static clap_output_events_t output{nullptr, [](const clap_output_events_t *, const clap_event_header_t *h) {
                                       if (reject)
                                           return false;
                                       if (h->type == CLAP_EVENT_NOTE_END && endedNotes)
                                           endedNotes->push_back(
                                               reinterpret_cast<const clap_event_note_t *>(h)->note_id);
                                       if (h->type != CLAP_EVENT_NOTE_END)
                                           sent.push_back(h->type);
                                       return true;
                                   }};
static clap_host_t host{CLAP_VERSION,
                        nullptr,
                        "test",
                        "hdslave",
                        "",
                        "1",
                        [](const clap_host_t *, const char *) -> const void * { return nullptr; },
                        [](const clap_host_t *) { assert(false); },
                        [](const clap_host_t *) {},
                        [](const clap_host_t *) {}};
static const clap_plugin_t *p;
#if defined(COUNT_CALLBACKS)
extern "C" __attribute__((used, noinline)) void measure_begin() {
    asm volatile("nop" ::: "memory");
}
extern "C" __attribute__((used, noinline)) void measure_end() {
    asm volatile("nop; nop" ::: "memory");
}
#endif
static void block(Events &ev, float *l, float *r, int n, const clap_event_transport_t *transport = nullptr) {
    float *channels[] = {l, r};
    clap_audio_buffer_t out{channels, nullptr, 2, 0, 0};
    clap_process_t b{};
    b.frames_count = n;
    b.transport = transport;
    b.audio_outputs = &out;
    b.audio_outputs_count = 1;
    b.in_events = &ev.in;
    b.out_events = &output;
#ifdef COUNT_CALLBACKS
    measure_begin();
#endif
    assert(p->process(p, &b) != CLAP_PROCESS_ERROR);
#ifdef COUNT_CALLBACKS
    measure_end();
#endif
    for (int i = 0; i < n; ++i)
        assert(std::isfinite(l[i]) && std::abs(l[i]) < 1 && l[i] == r[i]);
}
static Stereo render(Events &schedule, int size, int chunk = 64) {
    p->reset(p);
    Stereo l(size), r(size);
    Events ev;
    size_t index = 0;
    for (int pos = 0; pos < size; pos += chunk) {
        int n = std::min(chunk, size - pos);
        ev.list.clear();
        while (index < schedule.list.size() && int(schedule.list[index].header.time) < pos + n) {
            auto a = schedule.list[index++];
            a.header.time -= pos;
            ev.list.push_back(a);
        }
        block(ev, l.data() + pos, r.data() + pos, n);
    }
    return l;
}
static float peak(const Stereo &s, int from = 0) {
    float m = 0;
    for (size_t i = from; i < s.size(); ++i)
        m = std::max(m, std::abs(s[i]));
    return m;
}
#ifdef COUNT_CALLBACKS
static void bench() {
    for (int mode = 0; mode < 4; ++mode) {
        p->reset(p);
        Events ev;
        float l[64], r[64];
        Stereo sound;
        for (int b = 0; b < 128; ++b) {
            ev.list.clear();
            if (b % (mode == 2 ? 8 : 64) == 0) {
                for (int j = 0; j < (mode ? 8 : 1); ++j)
                    ev.note(0, CLAP_EVENT_NOTE_ON, 42 + j, .9, mode ? b * 32 + j : -1);
                if (mode == 2)
                    for (int j = 0; j < 8; ++j)
                        ev.note(12, CLAP_EVENT_NOTE_ON, 51 + j, .8, b * 32 + 8 + j);
            }
            if (mode == 3)
                for (int j = 1; j <= 16; ++j)
                    ev.param(j, Volume, 60 + (j + b) % 20);
            block(ev, l, r, 64);
            sound.insert(sound.end(), l, l + 64);
        }
        assert(peak(sound) > .05);
        printf("scene %d %016llx\n", mode, (unsigned long long)hashAudio(sound));
    }
}
#else
static void bench() {
    using clock = std::chrono::steady_clock;
    for (int mode = 0; mode <= 3; ++mode) {
        p->reset(p);
        std::vector<double> cost;
        Events ev;
        float l[64], r[64];
        double pair = 0, first = 0, last = 0, maxStrike = 0;
        int over = 0, streak = 0, longest = 0;
        for (int b = 0; b < 16000; ++b) {
            ev.list.clear();
            bool strike = b % (mode == 2 ? 8 : 64) == 0;
            if (strike)
                for (int j = 0; j < (mode ? 8 : 1); ++j)
                    ev.note(0, CLAP_EVENT_NOTE_ON, 42 + j, .9, mode ? b * 32 + j : -1);
            if (mode == 2 && strike)
                for (int j = 0; j < 8; ++j)
                    ev.note(12, CLAP_EVENT_NOTE_ON, 51 + j, .8, b * 32 + 8 + j);
            if (mode == 3)
                for (int j = 1; j <= 16; ++j)
                    ev.param(j, Volume, 60 + (j + b) % 20);
            auto t = clock::now();
            block(ev, l, r, 64);
            double dt = std::chrono::duration<double, std::micro>(clock::now() - t).count();
            if (!b)
                first = dt;
            if (strike)
                maxStrike = std::max(dt, maxStrike);
            pair = std::max(pair, dt + last);
            last = dt;
            cost.push_back(dt);
            if (dt > 64000000. / 44100) {
                ++over;
                longest = std::max(longest, ++streak);
            } else
                streak = 0;
        }
        double sum = 0;
        for (auto v : cost)
            sum += v;
        std::sort(cost.begin(), cost.end());
        printf("scene %d n=16000 us mean %.2f first %.2f p99 %.2f p999 %.2f max %.2f strikeMax %.2f pair %.2f "
               "over %d run %d\n",
               mode, sum / 16000, first, cost[15839], cost[15983], cost.back(), maxStrike, pair, over, longest);
    }
}
#endif
static void voiceEvents() {
    // Identical timestamps must not cause repeated steals of slot zero.
    Events overflow, newest;
    for (int i = 0; i < 16; ++i) {
        overflow.note(0, CLAP_EVENT_NOTE_ON, 40 + i, .85, i);
        if (i >= 8)
            newest.note(0, CLAP_EVENT_NOTE_ON, 40 + i, .85, i);
    }
    assert(render(overflow, 2048) == render(newest, 2048));

    // Leave the oldest, pedalled note sounding. The newer release tail on channel 1 goes first.
    Events sustained;
    for (int i = 0; i < 8; ++i)
        sustained.note(0, CLAP_EVENT_NOTE_ON, 40 + i, .85, i, i == 1 ? 1 : 0);
    sustained.midi(10, 176, 64, 127);
    sustained.note(12, CLAP_EVENT_NOTE_OFF, 40, 0, 0);
    sustained.note(13, CLAP_EVENT_NOTE_OFF, 41, 0, 1, 1);
    sustained.note(50, CLAP_EVENT_NOTE_ON, 55, .9, 8);
    for (int i = 1; i <= 8; ++i)
        sustained.note(80, CLAP_EVENT_NOTE_CHOKE, -1, 0, i, -1);
    assert(peak(render(sustained, 2048), 100) > .01f);

    // Tuning at note-on matches a pre-bent channel even between control ticks.
    Events tuned, bent;
    for (Events *e : {&tuned, &bent}) {
        e->note(0, CLAP_EVENT_NOTE_ON, 40, .91, 1);
        if (e == &bent)
            e->midi(1, 225, 0, 96);
        e->note(1, CLAP_EVENT_NOTE_ON, 60, .93, 2, 1);
    }
    tuned.tune(1, 60, 2, 1, 1.);
    auto expected = render(bent, 2048);
    assert(render(tuned, 2048) == expected);
    assert(render(tuned, 2048, 1) == expected);
}
// Measure the public output independently of its exact sample fingerprint. The default
// has a bright velocity-dependent strike and shorter decays further up the keyboard.
static void bassResponse() {
    constexpr int window = 5292; // 120 ms at 44.1 kHz
    constexpr int late = 66150;  // 1.5 seconds
    auto level = [](const float *x) {
        double energy = 0;
        for (int j = 0; j < window; ++j)
            energy += double(x[j]) * x[j];
        return 10 * std::log10(energy / window);
    };
    auto partial = [](const float *x, double hz) {
        double re = 0, im = 0;
        for (int j = 0; j < window; ++j) {
            double t = 6.283185307179586 * j;
            double y = x[j] * (.5 - .5 * std::cos(t / (window - 1)));
            re += y * std::cos(t * hz / 44100);
            im += y * std::sin(t * hz / 44100);
        }
        return 10 * std::log10(re * re + im * im);
    };
    auto strike = [](int key, int v) {
        Events ev;
        ev.note(0, CLAP_EVENT_NOTE_ON, key, v / 127., 7);
        return render(ev, late + window);
    };
    for (const auto &point : {std::pair{36, 17.5}, {48, 18.1}, {60, 19.7}, {72, 24.4}, {84, 29.2}}) {
        auto x = strike(point.first, 127);
        double drop = level(x.data()) - level(x.data() + late);
        assert(std::abs(drop - point.second) < .6);
    }
    for (const auto &point : {std::pair{43, .3}, {85, 8.6}, {127, 19.2}}) {
        auto x = strike(60, point.first);
        double balance = partial(x.data(), 130.8128) - partial(x.data(), 65.4064);
        assert(std::abs(balance - point.second) < .8);
    }
    auto soft = strike(51, 34);
    double balance = partial(soft.data(), 77.78) - partial(soft.data(), 38.89);
    assert(std::abs(balance + .96) < .4);
    assert(std::abs(level(soft.data()) + 16.54) < .3);

    // A second difference emphasizes the high, moving spurs on soft notes
    // and the control-rate whistle immediately after note-off.
    auto roughness = [](const Stereo &x, int start, int end) {
        double sum = 0;
        for (int n = start; n < end; ++n) {
            double d = x[n - 1] - 2. * x[n] + x[n + 1];
            sum += d * d;
        }
        return 10 * std::log10(sum / (end - start));
    };
    for (int key : {51, 55, 58}) {
        Events pluck;
        pluck.midi(0, 144, key, 34);
        pluck.midi(11025, 128, key, 0);
        auto x = render(pluck, 15000);
        assert(peak(x) > .1f);
        assert(roughness(x, 1058, 9261) < -78.);
        assert(roughness(x, 11466, 13892) < -94.);
    }

    // Rapid repetitions of the only voice must preserve the output history.
    for (int velocity : {34, 85}) {
        Events phrase;
        phrase.midi(0, 144, 51, velocity);
        for (int n : {5512, 16538}) {
            phrase.midi(n, 128, 51, 0);
            phrase.midi(n, 144, 51, velocity);
        }
        auto held = render(phrase, 44100);
        assert(held == render(phrase, 44100, 257));
        for (int n : {5512, 16538}) {
            assert(std::abs(held[n] - held[n - 1]) < .01f);
            assert(std::abs(held[n + 1] - held[n]) < .01f);
        }
    }
    puts("PASS 1991 Bass octave decay, soft strikes and retrigger continuity");
}

#include "performance.h"

int main(int argc, char **argv) {
    assert(argc >= 3);
    auto lib = dlopen(argv[1], RTLD_LOCAL | RTLD_NOW);
    if (!lib) {
        std::fprintf(stderr, "%s\n", dlerror());
        return 1;
    }
    auto entry = static_cast<const clap_plugin_entry_t *>(dlsym(lib, "clap_entry"));
    assert(entry && entry->init(argv[1]));
    auto f = static_cast<const clap_plugin_factory_t *>(entry->get_factory(CLAP_PLUGIN_FACTORY_ID));
    assert(f && f->get_plugin_count(f) == 1);
    const auto *descriptor = f->get_plugin_descriptor(f, 0);
    assert(descriptor && std::strcmp(descriptor->id, "com.hdslave.latenightfm") == 0);
    const auto *discovery = static_cast<const clap_preset_discovery_factory_t *>(
        entry->get_factory(CLAP_PRESET_DISCOVERY_FACTORY_ID));
    assert(discovery && discovery->count(discovery) == 1);
    const auto *provider = discovery->get_descriptor(discovery, 0);
    assert(provider && std::strcmp(provider->id, "com.hdslave.latenightfm.presets") == 0);
    assert(std::strcmp(provider->name, "hdslave Late Night FM presets") == 0);
    assert(std::strcmp(descriptor->version, LATENIGHTFM_VERSION) == 0);
    assert(!f->create_plugin(f, &host, provider->id));
    p = f->create_plugin(f, &host, descriptor->id);
    assert(p && p->init(p));
    const auto *params = static_cast<const clap_plugin_params_t *>(p->get_extension(p, CLAP_EXT_PARAMS));
    const auto *presets =
        static_cast<const clap_plugin_preset_load_t *>(p->get_extension(p, CLAP_EXT_PRESET_LOAD));
    const auto *state = static_cast<const clap_plugin_state_t *>(p->get_extension(p, CLAP_EXT_STATE));
    assert(params && presets && state && params->count(p) == Count);
    for (int i = 0; i < Count; ++i) {
        double val = 0;
        assert(params->get_value(p, i, &val) && val == bass[i]);
        for (int j = spec(i).lo; j <= spec(i).hi; ++j) {
            char s[48];
            assert(params->value_to_text(p, i, j, s, sizeof(s)));
            assert(params->text_to_value(p, i, s, &val) && val == j);
        }
    }
    assert(!p->activate(p, NAN, 1, 64));
    assert(p->activate(p, argc == 5 ? 48000 : 44100, 1, 4096) && p->start_processing(p));
    if (argc >= 4) {
        if (argc == 5) {
            std::string scene = argv[3];
            int blocks = std::atoi(argv[4]);
            float l[128], r[128];
            Events ev;
            ev.list.reserve(32);
            for (int b = 0; b < blocks; b++) {
                ev.list.clear();
                if (scene != "idle" && b % (scene == "steal" ? 4 : 32) == 0) {
                    int voices = scene == "bass" ? 1 : 8;
                    for (int k = 0; k < voices; ++k)
                        ev.note(0, CLAP_EVENT_NOTE_ON, 42 + k, .9, voices == 1 ? -1 : b * 16 + k);
                    if (scene == "steal")
                        for (int k = 0; k < 8; ++k)
                            ev.note(12, CLAP_EVENT_NOTE_ON, 51 + k, .8, b * 16 + k + 8);
                }
                if (scene == "edit")
                    for (int j = 1; j <= 16; ++j)
                        ev.param(j * 7, op(2, Level), 55 + (j + b) % 30);
                block(ev, l, r, 128);
            }
        } else
            bench();
        p->stop_processing(p);
        p->deactivate(p);
        p->destroy(p);
        entry->deinit();
        dlclose(lib);
        return 0;
    }
    assert(std::strcmp(p->desc->name, "hdslave Late Night FM") == 0);
    std::string prefix = argv[2];
    auto load = [&](int i) {
        assert(presets->from_location(p, CLAP_PRESET_DISCOVERY_LOCATION_PLUGIN, nullptr, presetTable[i].key));
    };
    load(0);
    testPerformance(presets, params, state);
    load(0);
    voiceEvents();
    bassResponse();
    // A saved LNFM v2 patch retains the old pitch depth. Reloading uses the current default.
    Stream prior;
    assert(state->save(p, &prior.out));
    prior.bytes[6 + Depth] = 112 + 7;
    double depth = 0;
    assert(state->load(p, &prior.in) && params->get_value(p, Depth, &depth) && depth == 7);
    load(0);
    assert(params->get_value(p, Depth, &depth) && depth == 28);

    for (auto field : {Enabled, Level, Attack}) {
        load(0);
        Events mute;
        mute.param(0, op(1, field), 0);
        mute.midi(0, 144, 60, 85);
        assert(peak(render(mute, 4096)) == 0);
    }
    load(0);
    Events fade;
    fade.midi(0, 144, 51, 85);
    fade.param(4096, op(1, Enabled), 0);
    auto muted = render(fade, 44100);
    assert(peak(muted) > .1f && peak(muted, 34000) < 1e-7f);

    // A fixed-frequency sine on a legato overlap must complete its current gain ramp.
    auto tied = [&](bool overlap) {
        load(0);
        Events e;
        e.param(0, Mode, 2);
        e.param(0, op(1, RateScale), 0);
        e.param(0, op(1, Attack), 30);
        e.param(0, op(1, Fixed), 1);
        e.param(0, op(1, Ratio), 4);
        e.param(0, op(1, Range), 5);
        e.param(0, op(2, Enabled), 0);
        e.midi(0, 144, 60, 85);
        if (overlap)
            e.midi(14, 144, 61, 85);
        return render(e, 2048);
    };
    auto single = tied(false);
    assert(peak(single) > .1f && single == tied(true));

    // With a fast release the DC filter can still be charged at voice retirement.
    load(0);
    Events fast;
    fast.param(0, op(1, Release), 15);
    fast.param(0, op(2, Level), 0);
    fast.param(0, Depth, 0);
    fast.midi(0, 144, 36, 85);
    fast.midi(662, 128, 36, 0);
    auto tail = render(fast, 4096);
    assert(peak(tail) > .05f && peak(tail, 2048) == 0);
    for (int i = 920; i < 2048; ++i)
        assert(std::abs(tail[i] - tail[i - 1]) < .005f);
    assert(tail == render(fast, 4096, 1));
    puts("PASS saved pitch, muted sine operators, legato continuity and fast release");
    load(0);
    Events notes;
    notes.note(7, CLAP_EVENT_NOTE_ON, 57, .9, 15);
    notes.note(16000, CLAP_EVENT_NOTE_OFF, 57, 0, 15);
    load(0);
    auto reference = render(notes, 44100);
    fprintf(stderr, "peak %f remaining %.9f at 39000, last %.10f\n", peak(reference), peak(reference, 39000),
            peak(reference, 44099));
    assert(peak(reference) > .15f && peak(reference, 39000) < 1e-6f && peak(reference, 43000) == 0);
    for (int i = 0; i < 7; ++i)
        assert(reference[i] == 0);
    auto fp = std::fopen((prefix + ".txt").c_str(), "w");
    assert(fp);
    for (int i = 0; i < Presets; ++i) {
        load(i);
        auto s = render(notes, 44100);
        assert(peak(s) > .01);
        for (int n : {1, 37, 128, 4096}) {
            load(i);
            assert(render(notes, 44100, n) == s);
        }
        std::fprintf(fp, "%s %016llx\n", presetTable[i].key, (unsigned long long)hashAudio(s));
    }
    Events e;
    for (int j = 0; j < 8; ++j)
        e.note(0, CLAP_EVENT_NOTE_ON, 40 + j, .9, j);
    for (int j = 0; j < 8; ++j)
        e.note(12, CLAP_EVENT_NOTE_ON, 48 + j, .82, j + 8);
    for (int i = 1; i <= 8; ++i) {
        e.param(1000 * i, Algorithm, i);
        e.param(1000 * i + 7, op(1, Wave), i);
        e.param(1000 * i + 9, op(2, Level), i * 12);
    }
    e.note(9000, CLAP_EVENT_NOTE_CHOKE, -1, 0);
    load(0);
    auto stress = render(e, 10240);
    assert(peak(stress, 9000) == 0 && peak(stress) > .1);
    for (int n : {1, 37, 128, 4096}) {
        load(0);
        assert(stress == render(e, 10240, n));
    }
    std::fprintf(fp, "steal %016llx\n", (unsigned long long)hashAudio(stress));
    std::fclose(fp);
    load(0);
    Events keys;
    keys.note(0, CLAP_EVENT_NOTE_ON, 55, 1);
    keys.note(0, CLAP_EVENT_NOTE_ON, 55, .7);
    keys.note(4500, CLAP_EVENT_NOTE_ON, 55, .85);
    keys.note(9000, CLAP_EVENT_NOTE_OFF, 55, 0);
    assert(peak(render(keys, 42000), 40000) == 0);
    keys.list.clear();
    keys.midi(0, 144, 52, 97);
    keys.midi(1, 176, 64, 127);
    keys.midi(60, 128, 52, 0);
    keys.midi(5000, 176, 121, 0);
    auto sustain = render(keys, 36000);
    assert(peak(sustain, 4500) > .05 && peak(sustain, 32000) == 0);
    keys.midi(7000, 144, 58, 97);
    for (int ch = 0; ch < 16; ++ch) {
        keys.midi(7400, 176 + ch, 120, 0);
        keys.midi(7400, 176 + ch, 123, 0);
    }
    assert(peak(render(keys, 8192), 7400) == 0);
    // All notes off releases the envelope, even with no prior CC 120.
    keys.list.clear();
    keys.midi(0, 144, 52, 100);
    keys.midi(5000, 176, 123, 0);
    auto released = render(keys, 39000);
    assert(peak(released, 5000) > .01 && peak(released, 36000) == 0);
    keys.list.clear();
    keys.midi(0, 144, 52, 100);
    keys.midi(5000, 176, 120, 0);
    assert(peak(render(keys, 8192), 5000) == 0);
    // Loading on a running voice clears pedal, pitch, envelopes and smoothers together.
    float left[64], right[64];
    keys.list.clear();
    keys.midi(0, 224, 1, 7);
    keys.midi(0, 176, 64, 127);
    keys.param(0, Volume, 1);
    keys.note(0, CLAP_EVENT_NOTE_ON, 51, 1);
    block(keys, left, right, 64);
    load(0);
    keys.list.clear();
    keys.note(7, CLAP_EVENT_NOTE_ON, 57, .9, 15);
    block(keys, left, right, 64);
    assert(std::equal(left, left + 64, reference.begin()));
    Stream st;
    assert(state->save(p, &st.out));
    assert(st.bytes.size() == 6 + Count && st.bytes[4] == 2 && std::memcmp(st.bytes.data(), "LNFM", 4) == 0);
    p->stop_processing(p);
    p->deactivate(p);
    load(3);
    assert(state->load(p, &st.in));
    st.pos = 0;
    st.bytes[0] ^= 1;
    assert(!state->load(p, &st.in));
    st.bytes[0] ^= 1;
    st.pos = 0;
    st.bytes.pop_back();
    assert(!state->load(p, &st.in));
    assert(p->activate(p, 44100, 1, 4096) && p->start_processing(p));
    assert(render(notes, 44100) == reference);
    Events demo;
    constexpr int spacing = 66150; // 1.5 seconds, leaving room for a complete release.
    for (int i = 0; i < 6; ++i) {
        int k = i < 3 ? 60 : 48;
        demo.note(i * spacing, CLAP_EVENT_NOTE_ON, k, (i % 3 == 0 ? 48 : i % 3 == 1 ? 96 : 127) / 127., i);
        demo.note(i * spacing + 39200, CLAP_EVENT_NOTE_OFF, k, 0, i);
    }
    auto wav = render(demo, 6 * spacing);
    for (int i = 1; i <= 6; ++i)
        for (int j = i * spacing - 2205; j < i * spacing; ++j)
            assert(wav[j] == 0);
    assert(writeWav((prefix + ".wav").c_str(), wav, wav, 44100));
#ifdef SP16
    auto ui = static_cast<const sixteen_plugin_screen_t *>(p->get_extension(p, SIXTEEN_EXT_SCREEN));
    assert(ui);
    ui->on_open(p, 780, 285);
    std::vector<uint32_t> pixels(784 * 285);
    sixteen_screen_surface_t surface{sizeof(surface), 2, pixels.data(), 780, 285, 784, 0, 0};
    sixteen_screen_rect_t rect{};
    assert(ui->render(p, &surface, true, &rect, 1) == 1 && rect.width == 780 && rect.height == 285);
    assert(writePng((prefix + ".png").c_str(), pixels.data(), 780, 285, 784));
    assert(ui->render(p, &surface, false, &rect, 1) == 0);
    const auto initialPlay = pixels;
    std::fill(pixels.begin(), pixels.end(), 0);
    assert(ui->render(p, &surface, true, &rect, 1) == 1 && pixels == initialPlay);
    const auto *v1 = static_cast<const sixteen_plugin_screen_v1_t *>(p->get_extension(p, SIXTEEN_EXT_SCREEN_V1));
    assert(v1);
    auto tap = [&](int x, int y) {
        ui->touch(p, 0, x, y);
        ui->touch(p, 2, x, y);
    };
    auto swipe = [&](int x, int dy) {
        ui->touch(p, 0, x, 190);
        ui->touch(p, 1, x, 190 - dy);
        ui->touch(p, 2, x, 190 - dy);
    };
    auto bank = [&](int page) {
        uint32_t ids[6];
        char title[96]{};
        assert(v1->knobs(p, ids, title) && !std::strcmp(title, pages[page]));
        for (int j = 0; j < 6; j++)
            assert(ids[j] == unsigned(page * 6 + j));
    };
    bank(PlayPage);
    assert(writePng((prefix + "-play.png").c_str(), pixels.data(), 780, 285, 784));
    assert(ui->selector_turn(p, 1));
    bank(0);
    assert(ui->render(p, &surface, false, &rect, 1) == 1);
    assert(writePng((prefix + "-tone.png").c_str(), pixels.data(), 780, 285, 784));
    // Routing nodes and the operator row address the same four pitch banks.
    for (int i = 0; i < 4; ++i) {
        const int nodeX[] = {205, 136, 63, 63}, nodeY[] = {156, 156, 198, 113};
        tap(nodeX[i], nodeY[i]);
        bank(2 + 3 * i);
        tap(320, 14);
    }
    for (int page = 0; page < Pages; page++) {
        if (page == 0)
            tap(320, 14);
        else if (page == PlayPage)
            tap(180, 14);
        else if (page == 15)
            tap(590, 14);
        else if (page == 1 || page >= 16) {
            tap(715, 14);
            tap(page == 1 ? 57 : 183 + (page - 16) * 136, 51);
        } else {
            tap(460, 14);
            tap(55 + (page - 2) / 3 * 111, 51);
            tap(500 + (page - 2) % 3 * 111, 51);
        }
        bank(page);
        assert(ui->render(p, &surface, false, &rect, 1) == unsigned(page != 0));
        assert(ui->render(p, &surface, false, &rect, 1) == 0);
        // Check every encoder against an independent whole repaint. The host
        // must never have to upload a pixel outside the reported rectangle.
        for (int j = 0; j < 6; ++j) {
            int id = 6 * page + j;
            for (int value : {bass[id] == spec(id).hi ? spec(id).lo : spec(id).hi, bass[id]}) {
                Events edit;
                edit.param(0, id, value);
                params->flush(p, &edit.in, &output);
                auto before = pixels;
                assert(ui->render(p, &surface, false, &rect, 1) == 1);
                assert(rect.y > 0 && rect.x >= 0 && rect.x + rect.width <= 780 && rect.y + rect.height <= 285);
                if (page == PlayPage)
                    assert(rect.width <= 137);
                for (int y = 0; y < 285; y++)
                    for (int x = 0; x < 784; x++)
                        if (x < rect.x || x >= rect.x + rect.width || y < rect.y || y >= rect.y + rect.height)
                            assert(before[y * 784 + x] == pixels[y * 784 + x]);
                const auto incremental = pixels;
                assert(ui->render(p, &surface, true, &rect, 1) == 1 && pixels == incremental);
            }
        }
    }
    ui->selector_push(p);
    bank(PlayPage);
    ui->selector_push(p);
    bank(Pages - 1);
    tap(460, 14);
    tap(276, 52);
    tap(610, 52);
    bank(9);
    assert(ui->render(p, &surface, false, &rect, 1) == 1);
    assert(writePng((prefix + "-env.png").c_str(), pixels.data(), 780, 285, 784));
    sent.clear();
    swipe(180, 42);
    reject = true;
    params->flush(p, nullptr, &output);
    reject = false;
    params->flush(p, nullptr, &output);
    assert((sent == std::vector<int>{CLAP_EVENT_PARAM_GESTURE_BEGIN, CLAP_EVENT_PARAM_VALUE,
                                     CLAP_EVENT_PARAM_GESTURE_END}));
    // A host echo at frame zero must not erase an unflushed edit or strand its gesture.
    sent.clear();
    constexpr int decay = op(3, Decay);
    swipe(180, -15);
    double edited, received;
    assert(params->get_value(p, decay, &edited) && edited > 0);
    Events echo;
    echo.param(0, decay, 0);
    params->flush(p, &echo.in, &output);
    assert(params->get_value(p, decay, &received) && received == edited);
    assert((sent == std::vector<int>{CLAP_EVENT_PARAM_GESTURE_BEGIN, CLAP_EVENT_PARAM_VALUE,
                                     CLAP_EVENT_PARAM_GESTURE_END}));
    params->flush(p, &echo.in, &output);
    assert(params->get_value(p, decay, &received) && received == 0);
    // Loading a preset cancels a gesture already reported to the host.
    ui->touch(p, 0, 180, 190);
    ui->touch(p, 1, 180, 164);
    sent.clear();
    params->flush(p, nullptr, &output);
    assert((sent == std::vector<int>{CLAP_EVENT_PARAM_GESTURE_BEGIN, CLAP_EVENT_PARAM_VALUE}));
    load(0);
    sent.clear();
    params->flush(p, &echo.in, &output);
    assert((sent == std::vector<int>{CLAP_EVENT_PARAM_GESTURE_END}));
    assert(params->get_value(p, decay, &received) && received == 0);
    ui->touch(p, 2, 180, 164);
    swipe(180, 26);
    load(0);
    sent.clear();
    params->flush(p, nullptr, &output);
    assert(sent.empty());
    tap(710, 14);
    tap(710, 51);
    bank(Pages - 1);
    sent.clear();
    swipe(55, -4);
    params->flush(p, nullptr, &output);
    double last = 0;
    assert(params->get_value(p, bField(4), &last) && last == bass[bField(4)] - 2 && sent.size() == 3);
    // A mode edit must reach the engine before a note in the very first frame.
    tap(595, 14);
    tap(55, 199);
    Events first;
    first.note(0, CLAP_EVENT_NOTE_ON, 55, .9);
    first.param(0, Mode, 0); // A host may echo the previous value after the key at the same offset.
    block(first, left, right, 64);
    assert(params->get_value(p, Mode, &last) && last == 2 && peak(Stereo(left, left + 64)) > .001);
    ui->on_close(p);
#elif defined(MPC)
    auto ui = static_cast<const sample_screen_t *>(p->get_extension(p, SAMPLE_SCREEN_CLAP));
    assert(ui);
    std::vector<uint32_t> pixels(320 * 218);
    sample_screen_frame_t frame{};
    frame.pixels = pixels.data();
    frame.width = frame.stride = 320;
    frame.height = 218;
    frame.redraw_all = 1;
    assert(ui->draw(p, &frame));
    assert(writePng((prefix + ".png").c_str(), pixels.data(), 320, 218, 320, 2));
    frame.redraw_all = 0;
    assert(!ui->draw(p, &frame));
    const auto initial = pixels;
    frame.pots[0] = 95;
    assert(ui->draw(p, &frame) && pixels != initial);
    const auto moved = pixels;
    assert(!ui->draw(p, &frame));
    frame.redraw_all = 1;
    assert(ui->draw(p, &frame) && pixels == moved);
    frame.redraw_all = 0;
    frame.pots_live[0] = 1;
    assert(ui->draw(p, &frame) && pixels != moved);
    sample_screen_input_t wheel{0, 3, 0};
    ui->input(p, &wheel);
    uint32_t ids[3];
    ui->controls(p, ids);
    assert(ids[0] == 3);
#endif
    p->stop_processing(p);
    p->deactivate(p);
    for (int hz : {8000, 48000, 96000, 192000}) {
        assert(p->activate(p, hz, 1, 4096) && p->start_processing(p));
        load(0);
        assert(peak(render(notes, 20000)) > .1);
        if (hz >= 96000) {
            // The FM clock has not advanced by frame one. Only frame-zero hits compete.
            Events loud, soft, same, consecutive;
            loud.midi(0, 144, 43, 124);
            soft.midi(1, 144, 43, 16);
            same.midi(0, 144, 43, 124);
            same.midi(0, 144, 43, 16);
            consecutive.midi(0, 144, 43, 124);
            consecutive.midi(1, 144, 43, 16);
            assert(render(same, 1024) == render(loud, 1024));
            auto expected = render(soft, 1024);
            assert(render(consecutive, 1024) == expected);
            assert(render(consecutive, 1024, 1) == expected);
        }
        p->stop_processing(p);
        p->deactivate(p);
    }
    p->destroy(p);
    entry->deinit();
    dlclose(lib);
    puts("PASS presets, block sizes, note IDs, MIDI, state, sample rates, stealing and output");
}
