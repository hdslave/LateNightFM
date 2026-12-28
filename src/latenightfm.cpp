#include <clap/clap.h>
#include <atomic>
#include <new>
#include <cstdlib>
#include "engine.h"
#include "ui/font.h"
#if defined(SP16)
#include <sixteen/screen.h>
#include <sixteen/screen-v1.h>
#elif defined(MPC)
#include "melodee_screen.h"
#include "sample_screen.h"
#elif defined(DESKTOP)
#include "desktop.h"
#ifdef LATENIGHTFM_VST3_INPUT
#include "vst3_input.h"
#endif
#endif

namespace latenightfm {
using Plugin = const clap_plugin_t *;
using Input = const clap_input_events_t *;
using Output = const clap_output_events_t *;
static const char *features[] = {CLAP_PLUGIN_FEATURE_INSTRUMENT, CLAP_PLUGIN_FEATURE_SYNTHESIZER,
                                 CLAP_PLUGIN_FEATURE_STEREO, nullptr};
const clap_plugin_descriptor_t descriptor = {CLAP_VERSION,
                                             "com.hdslave.latenightfm",
                                             "hdslave Late Night FM",
                                             "hdslave",
                                             "https://github.com/hdslave",
                                             "",
                                             "",
                                             LATENIGHTFM_VERSION,
                                             "Eight-voice four-operator FM tone generator",
                                             features};
static_assert(std::atomic<int>::is_always_lock_free);
constexpr int Groups = (Count + 31) / 32;
enum { ValueMask = 255, Pending = 256, Begin = 512, End = 1024 };
struct Instance {
    clap_plugin_t plugin{};
    const clap_host_t *host = nullptr;
    const clap_host_params_t *paramsHost = nullptr;
    Engine engine;
    // Main thread publishes a complete replacement under an odd/even sequence.
    // Individual edits carry their output status in the same word as the value.
    std::atomic<int> values[Count]{}, preset{0};
    std::atomic<unsigned> seq{0}, pending[Groups]{}, revision{1};
    unsigned applied = 0, painted = 0;
    bool open[Count]{};
    int page = 0, focus = 0, drag = -1, origin = 0, down = 0, width = 780, height = 285;
    bool editing = false;
    Output events = nullptr;
    uint32_t time = 0;
#if defined(SP16)
    Patch shown{};
    int shownPage = -1, shownDrag = -1;
    int priorPage = 0, operatorPage = 2, motionPage = 16, downX = 0, axis = 0;
    const sixteen_host_screen_t *screen = nullptr;
    const clap_host_remote_controls_t *remote = nullptr;
#elif defined(MPC)
    int pickup[3]{-1, -1, -1};
    const melodee_screen_host_t *oldHost = nullptr;
    const sample_screen_host_t *sampleHost = nullptr;
#elif defined(DESKTOP)
    Desktop *window = nullptr;
#endif
    void redraw() {
        ++revision;
#if defined(SP16)
        if (screen && screen->request_redraw)
            screen->request_redraw(host);
#elif defined(MPC)
        if (sampleHost && sampleHost->redraw)
            sampleHost->redraw(host, 0);
        else if (oldHost && oldHost->redraw)
            oldHost->redraw(host, 0);
#endif
    }
    int get(int i) const { return (values[i].load() & ValueMask) - 112; }
    void mark(int i) { pending[i / 32].fetch_or(1u << (i % 32)); }
    void ask() {
        if (paramsHost && paramsHost->request_flush)
            paramsHost->request_flush(host);
        if (host->request_process)
            host->request_process(host);
    }
    void edit(int i, int v, int flags) {
        int cur = values[i].load();
        do {
            int word = (std::clamp(v, spec(i).lo, spec(i).hi) + 112) | flags | (cur & ~ValueMask);
            if (values[i].compare_exchange_weak(cur, word))
                break;
        } while (true);
        mark(i);
        redraw();
        ask();
    }
    void load(const Patch &p, int index) {
        drag = -1;
        ++seq;
        for (int i = 0; i < Count; ++i)
            values[i] = p[i] + 112;
        preset = index;
        ++seq;
        if (paramsHost && paramsHost->rescan)
            paramsHost->rescan(host, CLAP_PARAM_RESCAN_VALUES | CLAP_PARAM_RESCAN_TEXT);
        redraw();
        ask();
    }
    void sync() {
        unsigned before = seq.load();
        if (applied == before || (before & 1))
            return;
        Patch fresh;
        for (int i = 0; i < Count; ++i)
            fresh[i] = get(i);
        if (before != seq.load())
            return;
        engine.endAll();
        engine.p = fresh;
        engine.reset();
        applied = before;
        for (int i = 0; i < Count; ++i)
            if (open[i]) {
                // The load cancelled this drag. Close it before processing frame-zero automation.
                clap_event_param_gesture_t end{
                    {sizeof(end), 0, CLAP_CORE_EVENT_SPACE_ID, CLAP_EVENT_PARAM_GESTURE_END, CLAP_EVENT_IS_LIVE},
                    clap_id(i)};
                if (events && events->try_push(events, &end.header))
                    open[i] = false;
                else
                    mark(i);
            }
    }
    void drain(bool preview = false) {
        for (int j = 0; j < Groups; ++j) {
            unsigned bits = pending[j].load();
            if (!bits)
                continue;
            if (!preview)
                bits = pending[j].exchange(0);
            while (bits) {
                int i = j * 32 + __builtin_ctz(bits);
                bits &= bits - 1;
                int cur = values[i].load();
                if (applied != seq.load()) {
                    mark(i);
                    continue;
                }
                int v = (cur & ValueMask) - 112;
                engine.change(i, v);
                if (preview)
                    continue;
                auto send = [&](const clap_event_header_t &e) { return events && events->try_push(events, &e); };
                auto gesture = [&](uint16_t type) {
                    clap_event_param_gesture_t g{
                        {sizeof(g), 0, CLAP_CORE_EVENT_SPACE_ID, type, CLAP_EVENT_IS_LIVE}, clap_id(i)};
                    return send(g.header);
                };
                int left = cur;
                if ((left & Begin) && !open[i]) {
                    if (gesture(CLAP_EVENT_PARAM_GESTURE_BEGIN))
                        open[i] = true;
                    else {
                        mark(i);
                        continue;
                    }
                }
                left &= ~Begin;
                if (left & Pending) {
                    clap_event_param_value_t e{
                        {sizeof(e), 0, CLAP_CORE_EVENT_SPACE_ID, CLAP_EVENT_PARAM_VALUE, CLAP_EVENT_IS_LIVE},
                        clap_id(i),
                        nullptr,
                        -1,
                        -1,
                        -1,
                        -1,
                        double(v)};
                    if (send(e.header))
                        left &= ~Pending;
                }
                if (!(left & Pending) && open[i] && ((left & End) || !(cur & ~ValueMask))) {
                    if (gesture(CLAP_EVENT_PARAM_GESTURE_END))
                        open[i] = false;
                    else
                        left |= End;
                }
                if (!open[i])
                    left &= ~End;
                if (values[i].compare_exchange_strong(cur, left) && (left & ~ValueMask))
                    mark(i);
            }
        }
    }
    void transport(const clap_event_transport_t &tr) {
        engine.transport(tr.flags & CLAP_TRANSPORT_HAS_TEMPO ? tr.tempo : engine.tempo,
                         tr.flags & CLAP_TRANSPORT_IS_PLAYING, tr.flags & CLAP_TRANSPORT_HAS_BEATS_TIMELINE,
                         tr.song_pos_beats / double(CLAP_BEATTIME_FACTOR), time);
    }
    void event(const clap_event_header_t *h, uint64_t frameStart) {
#ifdef LATENIGHTFM_VST3_INPUT
        Vst3ExpandedEvent decoded;
        if (h && h->space_id == vst3InputSpace)
            h = decoded.decode(h);
#endif
        if (!h || h->space_id != CLAP_CORE_EVENT_SPACE_ID)
            return;
        auto &e = engine;
        switch (h->type) {
        case CLAP_EVENT_PARAM_VALUE: {
            if (h->size < sizeof(clap_event_param_value_t))
                return;
            auto &ev = *reinterpret_cast<const clap_event_param_value_t *>(h);
            if (ev.param_id >= Count || !std::isfinite(ev.value))
                return;
            int i = int(ev.param_id),
                v = int(std::round(std::clamp(ev.value, double(spec(i).lo), double(spec(i).hi))));
            if (applied != seq.load())
                return;
            int prev = values[i].load();
            // A host echo must not clear a queued edit, its retry flags or a live drag.
            // Automation resumes as soon as the host accepts the end of the gesture.
            if ((prev & ~ValueMask) || open[i])
                return;
            if (prev == v + 112 && e.p[i] == v)
                return;
            if (applied == seq.load() && values[i].compare_exchange_strong(prev, v + 112)) {
                e.change(i, v, time);
                redraw();
            }
            break;
        }
        case CLAP_EVENT_NOTE_ON:
        case CLAP_EVENT_NOTE_OFF:
        case CLAP_EVENT_NOTE_CHOKE: {
            if (h->size < sizeof(clap_event_note_t))
                return;
            auto &n = *reinterpret_cast<const clap_event_note_t *>(h);
            if (n.port_index > 0)
                return;
            if (h->type == CLAP_EVENT_NOTE_ON) {
                if (n.port_index == 0 && std::isfinite(n.velocity))
                    e.on(n.channel, n.key, n.note_id, std::max(1, int(std::clamp(n.velocity, 0., 1.) * 127 + .5)),
                         frameStart, time);
            } else
                e.off(n.channel, n.key, n.note_id, h->type == CLAP_EVENT_NOTE_CHOKE, time);
            break;
        }
        case CLAP_EVENT_TRANSPORT:
            if (h->size >= sizeof(clap_event_transport_t))
                transport(*reinterpret_cast<const clap_event_transport_t *>(h));
            break;
        case CLAP_EVENT_NOTE_EXPRESSION: {
            if (h->size < sizeof(clap_event_note_expression_t))
                return;
            auto &n = *reinterpret_cast<const clap_event_note_expression_t *>(h);
            if (n.port_index > 0 || !std::isfinite(n.value))
                return;
            if (n.expression_id == CLAP_NOTE_EXPRESSION_TUNING)
                e.expression(n.channel, n.key, n.note_id, float(std::clamp(n.value, -120., 120.)), false);
            else if (n.expression_id == CLAP_NOTE_EXPRESSION_PRESSURE)
                e.expression(n.channel, n.key, n.note_id, float(std::clamp(n.value, 0., 1.)), true);
            break;
        }
        case CLAP_EVENT_MIDI: {
            if (h->size < sizeof(clap_event_midi_t))
                return;
            auto &m = *reinterpret_cast<const clap_event_midi_t *>(h);
            if (m.port_index != 0)
                return;
            int a = m.data[0] & 240, ch = m.data[0] & 15, k = m.data[1] & 127, v = m.data[2] & 127;
            if (a == 144 && v)
                e.on(ch, k, -1, v, frameStart, time);
            else if (a == 128 || a == 144)
                e.off(ch, k, -1, false, time);
            else if (a == 160)
                e.expression(ch, k, -1, v / 127.f, true);
            else if (a == 208)
                e.channelPressure[ch] = k / 127.f;
            else if (a == 224)
                e.bend[ch] = (k + v * 128 - 8192) / 8192.f;
            else if (a == 176) {
                if (k == 1)
                    e.wheel[ch] = v / 127.f;
                if (k == 68)
                    e.tie[ch] = v >= 64;
                if (k == 84 && e.p[Mode])
                    e.portamento[ch] = v;
                if (k == 64)
                    e.sustain(ch, v >= 64);
                if (k == 120 || k == 123) {
                    e.portamento[ch] = -1;
                    e.tie[ch] = false;
                    e.sustain(ch, false);
                    e.off(ch, -1, -1, k == 120, time);
                }
                if (k == 121)
                    e.resetControllers(ch);
            }
            break;
        }
        }
    }
    bool deliver(Input in, Output out, float *l, float *r, uint32_t frames,
                 const clap_event_transport_t *tr = nullptr) {
        events = out;
        time = 0;
        sync();
        if (tr)
            transport(*tr);
        uint32_t n = in ? in->size(in) : 0;
        auto render = [&](uint32_t to) {
            // Events split the block. No FM clocks advance over a silent span.
            if (time < to && !engine.sounding()) {
                std::fill(l + time, l + to, 0.f);
                std::fill(r + time, r + to, 0.f);
                time = to;
                return;
            }
            while (time < to) {
                float y = engine.render();
                l[time] = r[time] = y;
                ++time;
            }
        };
        uint64_t frameStart = engine.order;
        bool sent = false, previewed = false;
        for (uint32_t i = 0; i < n; ++i) {
            auto h = in->get(in, i);
            if (!h)
                continue;
            if (!sent && h->time) {
                drain();
                sent = true;
            } else if (!sent && !previewed && frames && h->type != CLAP_EVENT_PARAM_VALUE) {
                // A strike needs the local edits now. Keep their flags until all
                // frame-zero host echoes have been seen, even ones after the note.
                drain(true);
                previewed = true;
            }
            if (frames && h->time >= frames)
                continue;
            if (frames && h->time > time) {
                render(h->time);
                frameStart = engine.order;
            }
#ifndef LATENIGHTFM_VST3_INPUT
            if (!frames && h->type != CLAP_EVENT_PARAM_VALUE)
                continue;
#endif
            // The VST3 adapter sends zero-sample note-offs and pedal changes through flush.
            event(h, frameStart);
        }
        if (!sent)
            drain();
        render(frames);
        events = nullptr;
        engine.hostFrame += frames;
        if (engine.sounding() || applied != seq.load())
            return true;
        for (auto &bits : pending)
            if (bits.load())
                return true;
        return false;
    }
};
static Instance &of(Plugin p) {
    return *static_cast<Instance *>(p->plugin_data);
}
static Instance &self(const void *p) {
    return of(static_cast<Plugin>(p));
}
template <class T> const T *extension(Instance &s, const char *name) {
    return s.host->get_extension ? static_cast<const T *>(s.host->get_extension(s.host, name)) : nullptr;
}
static bool selectPreset(Plugin p, uint32_t kind, const char *location, const char *key) {
    auto &s = of(p);
    auto hp = extension<clap_host_preset_load_t>(s, CLAP_EXT_PRESET_LOAD);
    if (kind == CLAP_PRESET_DISCOVERY_LOCATION_PLUGIN && key)
        for (int i = 0; i < Presets; ++i) {
            if (std::strcmp(key, presetTable[i].key))
                continue;
            s.load(presetTable[i].data, i);
            if (hp && hp->loaded)
                hp->loaded(s.host, kind, location, key);
            return true;
        }
    if (hp && hp->on_error)
        hp->on_error(s.host, kind, location, key, 0, "Unknown preset");
    return false;
}
static constexpr uint8_t stateVersion = 2;
static constexpr uint8_t stateTag[] = {'L', 'N', 'F', 'M'};
static bool save(Plugin p, const clap_ostream_t *stream) {
    auto &s = of(p);
    uint8_t data[6 + Count];
    std::memcpy(data, stateTag, sizeof(stateTag));
    data[4] = stateVersion;
    data[5] = uint8_t(s.preset.load());
    for (int i = 0; i < Count; ++i)
        data[6 + i] = uint8_t(s.get(i) + 112);
    for (size_t pos = 0; pos < sizeof(data);) {
        auto n = stream->write(stream, data + pos, sizeof(data) - pos);
        if (n <= 0 || uint64_t(n) > sizeof(data) - pos)
            return false;
        pos += size_t(n);
    }
    return true;
}
static bool restore(Plugin p, const clap_istream_t *stream) {
    uint8_t data[6 + Count];
    size_t pos = 0;
    auto readTo = [&](size_t end) {
        while (pos < end) {
            auto n = stream->read(stream, data + pos, end - pos);
            if (n <= 0 || uint64_t(n) > end - pos)
                return false;
            pos += size_t(n);
        }
        return true;
    };
    if (!readTo(6) || std::memcmp(data, stateTag, sizeof(stateTag)) || data[4] != stateVersion ||
        data[5] >= Presets || !readTo(sizeof(data)))
        return false;
    Patch fresh;
    for (int i = 0; i < Count; ++i) {
        int v = data[6 + i] - 112;
        if (v < spec(i).lo || v > spec(i).hi)
            return false;
        fresh[i] = v;
    }
    of(p).load(fresh, data[5]);
    return true;
}
static bool info(Plugin, uint32_t index, clap_param_info_t *out) {
    if (index >= Count)
        return false;
    int i = int(index);
    auto d = spec(i);
    *out = {};
    out->id = index;
    out->flags = CLAP_PARAM_IS_AUTOMATABLE | CLAP_PARAM_IS_STEPPED;
    out->min_value = d.lo;
    out->max_value = d.hi;
    out->default_value = bass[i];
    std::snprintf(out->module, sizeof(out->module), "%s", pages[i / 6]);
    if (i >= Variation)
        std::snprintf(out->name, sizeof(out->name), "B%d %s", 1 + (i - Variation) / 6, d.name);
    else if (i < Globals || i >= Original)
        std::snprintf(out->name, sizeof(out->name), "%s", d.name);
    else
        std::snprintf(out->name, sizeof(out->name), "OP%d %s", (i - Globals) / Fields + 1, d.name);
    return true;
}
static bool parse(Plugin, clap_id id, const char *str, double *val) {
    if (id >= Count || !str)
        return false;
    char label[32];
    for (int i = spec(id).lo; i <= spec(id).hi; ++i) {
        format(id, i, label, sizeof(label));
        if (!std::strcmp(label, str)) {
            *val = i;
            return true;
        }
    }
    char *end = nullptr;
    double v = std::strtod(str, &end);
    if (end == str || *end || !std::isfinite(v) || v < spec(id).lo || v > spec(id).hi)
        return false;
    *val = std::round(v);
    return true;
}
static const clap_plugin_params_t paramExt = {
    [](Plugin) { return uint32_t(Count); },
    info,
    [](Plugin p, clap_id i, double *v) {
        if (i >= Count)
            return false;
        *v = of(p).get(i);
        return true;
    },
    [](Plugin, clap_id i, double v, char *str, uint32_t size) {
        if (i >= Count || !size || !std::isfinite(v))
            return false;
        format(i, int(std::round(std::clamp(v, double(spec(i).lo), double(spec(i).hi)))), str, size);
        return true;
    },
    parse,
    [](Plugin p, Input in, Output out) { of(p).deliver(in, out, nullptr, nullptr, 0); }};
static const clap_plugin_audio_ports_t audio = {[](Plugin, bool in) { return in ? 0u : 1u; },
                                                [](Plugin, uint32_t i, bool in, clap_audio_port_info_t *a) {
                                                    if (i || in)
                                                        return false;
                                                    *a = {};
                                                    a->flags = CLAP_AUDIO_PORT_IS_MAIN;
                                                    a->channel_count = 2;
                                                    a->port_type = CLAP_PORT_STEREO;
                                                    a->in_place_pair = CLAP_INVALID_ID;
                                                    std::strcpy(a->name, "Stereo");
                                                    return true;
                                                }};
static const clap_plugin_note_ports_t notes = {[](Plugin, bool in) { return in ? 1u : 0u; },
                                               [](Plugin, uint32_t i, bool in, clap_note_port_info_t *a) {
                                                   if (i || !in)
                                                       return false;
                                                   *a = {};
                                                   a->preferred_dialect = CLAP_NOTE_DIALECT_CLAP;
                                                   a->supported_dialects =
                                                       CLAP_NOTE_DIALECT_CLAP | CLAP_NOTE_DIALECT_MIDI;
                                                   std::strcpy(a->name, "Notes");
                                                   return true;
                                               }};
static const clap_plugin_remote_controls_t remoteExt = {
    [](Plugin) { return uint32_t(Pages); },
    [](Plugin, uint32_t page, clap_remote_controls_page_t *out) {
        if (page >= Pages)
            return false;
        *out = {};
        out->page_id = page;
        std::strcpy(out->page_name, pages[page]);
        for (unsigned i = 0; i < 8; ++i)
            out->param_ids[i] = i < 6 ? page * 6 + i : CLAP_INVALID_ID;
        return true;
    }};
#include "panel.h"
static const void *query(Plugin, const char *id) {
    static const clap_plugin_state_t state{save, restore};
    static const clap_plugin_preset_load_t presets{selectPreset};
    if (!id)
        return nullptr;
    auto is = [&](const char *name) { return std::strcmp(id, name) == 0; };
    if (is(CLAP_EXT_PARAMS))
        return &paramExt;
    if (is(CLAP_EXT_AUDIO_PORTS))
        return &audio;
    if (is(CLAP_EXT_NOTE_PORTS))
        return &notes;
    if (is(CLAP_EXT_REMOTE_CONTROLS) || is(CLAP_EXT_REMOTE_CONTROLS_COMPAT))
        return &remoteExt;
    if (is(CLAP_EXT_PRESET_LOAD) || is(CLAP_EXT_PRESET_LOAD_COMPAT))
        return &presets;
    if (is(CLAP_EXT_STATE))
        return &state;
#if defined(SP16)
    if (is(SIXTEEN_EXT_SCREEN))
        return &screen2;
    if (is(SIXTEEN_EXT_SCREEN_V1))
        return &screen1;
#elif defined(MPC)
    if (is(MELODEE_SCREEN_CLAP))
        return &melodeeScreen;
    if (is(SAMPLE_SCREEN_CLAP))
        return &sampleScreen;
#elif defined(DESKTOP)
    if (is(CLAP_EXT_GUI))
        return &gui;
#endif
    return nullptr;
}
static bool init(Plugin p) {
    auto &s = of(p);
    s.paramsHost = extension<clap_host_params_t>(s, CLAP_EXT_PARAMS);
#if defined(SP16)
    auto h = extension<sixteen_host_screen_t>(s, SIXTEEN_EXT_SCREEN_HOST);
    if (h && h->struct_size >= sizeof(*h) && h->version >= 2)
        s.screen = h;
    s.remote = extension<clap_host_remote_controls_t>(s, CLAP_EXT_REMOTE_CONTROLS);
#elif defined(MPC)
    s.oldHost = extension<melodee_screen_host_t>(s, MELODEE_SCREEN_CLAP_HOST);
    s.sampleHost = extension<sample_screen_host_t>(s, SAMPLE_SCREEN_CLAP_HOST);
#endif
    return true;
}
static clap_process_status process(Plugin p, const clap_process_t *b) {
    if (!b->audio_outputs_count || b->audio_outputs[0].channel_count < 2 || !b->audio_outputs[0].data32)
        return CLAP_PROCESS_ERROR;
    auto &o = b->audio_outputs[0];
    o.constant_mask = 0;
    return of(p).deliver(b->in_events, b->out_events, o.data32[0], o.data32[1], b->frames_count, b->transport)
               ? CLAP_PROCESS_CONTINUE
               : CLAP_PROCESS_SLEEP;
}
static Plugin create(const clap_plugin_factory_t *, const clap_host_t *host, const char *id) {
    if (!host || !clap_version_is_compatible(host->clap_version) || !id || std::strcmp(id, descriptor.id))
        return nullptr;
    auto *s = new (std::nothrow) Instance;
    if (!s)
        return nullptr;
    s->host = host;
#if defined(SP16)
    s->page = PlayPage;
#endif
    for (int i = 0; i < Count; ++i)
        s->values[i] = bass[i] + 112;
    s->engine.user = s;
    s->engine.ended = [](void *user, int channel, int key, int id) {
        auto &a = *static_cast<Instance *>(user);
        if (!a.events || id < 0)
            return;
        clap_event_note_t e{{sizeof(e), a.time, CLAP_CORE_EVENT_SPACE_ID, CLAP_EVENT_NOTE_END, 0},
                            id,
                            0,
                            int16_t(channel),
                            int16_t(key),
                            0};
        a.events->try_push(a.events, &e.header);
    };
    s->plugin = {&descriptor,
                 s,
                 init,
                 [](Plugin p) {
#ifdef DESKTOP
                     destroyEditor(p);
#endif
                     delete &of(p);
                 },
                 [](Plugin p, double rate, uint32_t, uint32_t) {
                     if (!(rate >= 8000 && rate <= 384000))
                         return false;
                     of(p).engine.setup(rate);
                     return true;
                 },
                 [](Plugin p) { of(p).engine.reset(); },
                 [](Plugin) { return true; },
                 [](Plugin) {},
                 [](Plugin p) { of(p).engine.reset(); },
                 process,
                 query,
                 [](Plugin) {}};
    return &s->plugin;
}
const clap_plugin_factory_t factory = {
    [](const clap_plugin_factory_t *) { return 1u; },
    [](const clap_plugin_factory_t *, uint32_t index) { return index ? nullptr : &descriptor; }, create};
// Preset discovery: one provider, one location inside the plug-in, the presets of presets.h.
const clap_preset_discovery_provider_descriptor presetProviderDescriptor{
    CLAP_VERSION, "com.hdslave.latenightfm.presets", "hdslave Late Night FM presets", "hdslave"};

bool providerInit(const clap_preset_discovery_provider *provider) {
    const auto *indexer = static_cast<const clap_preset_discovery_indexer *>(provider->provider_data);
    const clap_preset_discovery_location location{CLAP_PRESET_DISCOVERY_IS_FACTORY_CONTENT, "Factory",
                                                  CLAP_PRESET_DISCOVERY_LOCATION_PLUGIN, nullptr};
    return indexer->declare_location(indexer, &location);
}

void providerDestroy(const clap_preset_discovery_provider *provider) {
    delete provider;
}

bool providerMetadata(const clap_preset_discovery_provider *, uint32_t kind, const char *,
                      const clap_preset_discovery_metadata_receiver *r) {
    if (kind != CLAP_PRESET_DISCOVERY_LOCATION_PLUGIN)
        return false;
    const clap_universal_plugin_id plugin{"clap", descriptor.id};
    for (const auto &preset : presetTable) {
        if (!r->begin_preset(r, preset.name, preset.key))
            break;
        r->add_plugin_id(r, &plugin);
        r->set_flags(r, CLAP_PRESET_DISCOVERY_IS_FACTORY_CONTENT);
        r->add_creator(r, "hdslave");
    }
    return true;
}

const void *providerExtension(const clap_preset_discovery_provider *, const char *) {
    return nullptr;
}

uint32_t presetFactoryCount(const clap_preset_discovery_factory *) {
    return 1;
}
const clap_preset_discovery_provider_descriptor *presetFactoryDescriptor(const clap_preset_discovery_factory *,
                                                                         uint32_t index) {
    return index == 0 ? &presetProviderDescriptor : nullptr;
}
const clap_preset_discovery_provider *presetFactoryCreate(const clap_preset_discovery_factory *,
                                                          const clap_preset_discovery_indexer *indexer,
                                                          const char *id) {
    if (indexer == nullptr || id == nullptr || std::strcmp(id, presetProviderDescriptor.id) != 0)
        return nullptr;
    return new (std::nothrow) clap_preset_discovery_provider{&presetProviderDescriptor,
                                                             const_cast<clap_preset_discovery_indexer *>(indexer),
                                                             providerInit,
                                                             providerDestroy,
                                                             providerMetadata,
                                                             providerExtension};
}

const clap_preset_discovery_factory presetFactory{presetFactoryCount, presetFactoryDescriptor,
                                                  presetFactoryCreate};

bool entryInit(const char *) {
    return true;
}
void entryDeinit() {}
const void *entryFactory(const char *id) {
    if (std::strcmp(id, CLAP_PLUGIN_FACTORY_ID) == 0)
        return &factory;
    if (std::strcmp(id, CLAP_PRESET_DISCOVERY_FACTORY_ID) == 0 ||
        std::strcmp(id, CLAP_PRESET_DISCOVERY_FACTORY_ID_COMPAT) == 0)
        return &presetFactory;
    return nullptr;
}
} // namespace latenightfm

extern "C" CLAP_EXPORT const clap_plugin_entry clap_entry{CLAP_VERSION, latenightfm::entryInit,
                                                          latenightfm::entryDeinit, latenightfm::entryFactory};
