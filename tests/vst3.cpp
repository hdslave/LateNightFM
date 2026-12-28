#include <clap/clap.h>
#include <clap/ext/preset-load.h>

#include <pluginterfaces/base/funknown.h>
#include <pluginterfaces/base/ibstream.h>
#include <pluginterfaces/gui/iplugview.h>
#include <pluginterfaces/vst/ivstaudioprocessor.h>
#include <pluginterfaces/vst/ivstcomponent.h>
#include <pluginterfaces/vst/ivsteditcontroller.h>
#include <pluginterfaces/vst/ivstevents.h>
#include <pluginterfaces/vst/ivsthostapplication.h>
#include <pluginterfaces/vst/ivstmidicontrollers.h>
#include <pluginterfaces/vst/ivstparameterchanges.h>
#include <pluginterfaces/vst/ivstprocesscontext.h>
#include <pluginterfaces/vst/ivstunits.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <map>
#include <set>
#include <string>
#include <thread>
#include <vector>

#ifdef _WIN32
#include <windows.h>
#else
#include <CoreFoundation/CoreFoundation.h>
#endif

using namespace Steinberg;
using namespace Steinberg::Vst;
constexpr int maxBlock = 4096;
constexpr double rate = 44100;

#define CHECK(condition)                                                                                         \
    do {                                                                                                         \
        if (!(condition)) {                                                                                      \
            std::fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #condition);                            \
            std::exit(1);                                                                                        \
        }                                                                                                        \
    } while (false)
template <typename Base> struct HostInterface : Base {
    const TUID &iid;
    explicit HostInterface(const TUID &id) : iid(id) {}
    uint32 PLUGIN_API addRef() override { return 1; }
    uint32 PLUGIN_API release() override { return 1; }
    tresult PLUGIN_API queryInterface(const TUID id, void **object) override {
        if (std::memcmp(id, iid, sizeof(TUID)) == 0 || std::memcmp(id, FUnknown_iid, sizeof(TUID)) == 0) {
            *object = static_cast<Base *>(this);
            return kResultOk;
        }
        *object = nullptr;
        return kNoInterface;
    }
};

struct Host : HostInterface<IHostApplication> {
    Host() : HostInterface(IHostApplication_iid) {}
    tresult PLUGIN_API getName(String128 name) override {
        const char16_t label[] = u"LateNightFM VST3 test";
        std::copy(std::begin(label), std::end(label), name);
        return kResultOk;
    }
    tresult PLUGIN_API createInstance(TUID, TUID, void **object) override {
        *object = nullptr;
        return kNoInterface;
    }
};

// The host's side of the controller: user edits (begin, perform, end), restarts and the project's dirty flag.
struct Handler : IComponentHandler, IComponentHandler2 {
    int restarts = 0, begins = 0, ends = 0, dirty = 0;
    // The host's view of each edit: a begin for an edit already open, an end for none, or a value outside its
    // edit breaks it. And where each end came: the edits the host had been told by then.
    std::set<ParamID> open;
    int nested = 0, stray = 0, outside = 0;
    std::vector<std::pair<ParamID, ParamValue>> edits;
    std::vector<std::pair<ParamID, size_t>> endsAt;
    uint32 PLUGIN_API addRef() override { return 1; }
    uint32 PLUGIN_API release() override { return 1; }
    tresult PLUGIN_API queryInterface(const TUID id, void **object) override {
        *object = nullptr;
        if (std::memcmp(id, IComponentHandler_iid, sizeof(TUID)) == 0 ||
            std::memcmp(id, FUnknown_iid, sizeof(TUID)) == 0)
            *object = static_cast<IComponentHandler *>(this);
        else if (std::memcmp(id, IComponentHandler2_iid, sizeof(TUID)) == 0)
            *object = static_cast<IComponentHandler2 *>(this);
        return *object ? kResultOk : kNoInterface;
    }
    tresult PLUGIN_API beginEdit(ParamID id) override {
        ++begins;
        nested += open.insert(id).second ? 0 : 1;
        return kResultOk;
    }
    tresult PLUGIN_API performEdit(ParamID id, ParamValue v) override {
        outside += open.count(id) ? 0 : 1;
        edits.emplace_back(id, v);
        return kResultOk;
    }
    tresult PLUGIN_API endEdit(ParamID id) override {
        ++ends;
        stray += open.erase(id) ? 0 : 1;
        endsAt.emplace_back(id, edits.size());
        return kResultOk;
    }
    tresult PLUGIN_API restartComponent(int32) override {
        ++restarts;
        return kResultOk;
    }
    tresult PLUGIN_API setDirty(TBool state) override {
        dirty += state ? 1 : 0;
        return kResultOk;
    }
    tresult PLUGIN_API requestOpenEditor(FIDString) override { return kResultFalse; }
    tresult PLUGIN_API startGroupEdit() override { return kResultOk; }
    tresult PLUGIN_API finishGroupEdit() override { return kResultOk; }
};

struct Queue : HostInterface<IParamValueQueue> {
    ParamID id = 0;
    std::vector<std::pair<int32, ParamValue>> points;
    Queue() : HostInterface(IParamValueQueue_iid) {}
    ParamID PLUGIN_API getParameterId() override { return id; }
    int32 PLUGIN_API getPointCount() override { return int32(points.size()); }
    tresult PLUGIN_API getPoint(int32 i, int32 &offset, ParamValue &value) override {
        if (i < 0 || i >= getPointCount())
            return kResultFalse;
        offset = points[size_t(i)].first;
        value = points[size_t(i)].second;
        return kResultOk;
    }
    tresult PLUGIN_API addPoint(int32 offset, ParamValue value, int32 &index) override {
        index = int32(points.size());
        points.emplace_back(offset, value);
        return kResultOk;
    }
};

struct Changes : HostInterface<IParameterChanges> {
    std::vector<Queue> queues;
    size_t used = 0;
    Changes() : HostInterface(IParameterChanges_iid) { queues.resize(4096); }
    void clear() {
        for (size_t i = 0; i < used; ++i)
            queues[i].points.clear();
        used = 0;
    }
    Queue &queueFor(ParamID id) {
        for (size_t i = 0; i < used; ++i)
            if (queues[i].id == id)
                return queues[i];
        CHECK(used < queues.size());
        queues[used].id = id;
        return queues[used++];
    }
    void add(ParamID id, int32 offset, ParamValue value) {
        int32 index = 0;
        queueFor(id).addPoint(offset, value, index);
    }
    int32 PLUGIN_API getParameterCount() override { return int32(used); }
    IParamValueQueue *PLUGIN_API getParameterData(int32 i) override {
        return i >= 0 && size_t(i) < used ? &queues[size_t(i)] : nullptr;
    }
    IParamValueQueue *PLUGIN_API addParameterData(const ParamID &id, int32 &index) override {
        auto &q = queueFor(id);
        index = int32(&q - queues.data());
        return &q;
    }
};

struct Events : HostInterface<IEventList> {
    std::vector<Event> list;
    Events() : HostInterface(IEventList_iid) {}
    int32 PLUGIN_API getEventCount() override { return int32(list.size()); }
    tresult PLUGIN_API getEvent(int32 i, Event &e) override {
        if (i < 0 || i >= getEventCount())
            return kResultFalse;
        e = list[size_t(i)];
        return kResultOk;
    }
    tresult PLUGIN_API addEvent(Event &e) override {
        list.push_back(e);
        return kResultOk;
    }
};
IPluginFactory *vstFactory = nullptr;

template <typename T> T *query(FUnknown *object, const TUID iid) {
    void *out = nullptr;
    return object->queryInterface(iid, &out) == kResultOk ? static_cast<T *>(out) : nullptr;
}

struct VstSynth {
    Host host;
    Handler handler;
    IComponent *component = nullptr;
    IAudioProcessor *processor = nullptr;
    IEditController *controller = nullptr;
    IMidiMapping *midi = nullptr;
    std::map<std::string, ParameterInfo> byName;
    Changes changes, outChanges;
    Events events, outEvents;

    explicit VstSynth(bool activate = true) {
        PClassInfo info{};
        CHECK(vstFactory->countClasses() == 1 && vstFactory->getClassInfo(0, &info) == kResultOk);
        CHECK(std::strcmp(info.name, "hdslave Late Night FM") == 0);
        CHECK(std::strcmp(info.category, kVstAudioEffectClass) == 0);
        CHECK(vstFactory->createInstance(info.cid, IComponent_iid, reinterpret_cast<void **>(&component)) ==
                  kResultOk &&
              component);
        CHECK(component->initialize(&host) == kResultOk);
        processor = query<IAudioProcessor>(component, IAudioProcessor_iid);
        controller = query<IEditController>(component, IEditController_iid);
        midi = query<IMidiMapping>(component, IMidiMapping_iid);
        CHECK(processor && controller && midi);
        CHECK(controller->setComponentHandler(&handler) == kResultOk);
        for (int32 i = 0; i < controller->getParameterCount(); ++i) {
            ParameterInfo p{};
            CHECK(controller->getParameterInfo(i, p) == kResultOk);
            std::string name;
            for (int c = 0; c < 128 && p.title[c]; ++c)
                name += char(p.title[c]);
            byName.emplace(name, p);
        }
        if (activate)
            start();
    }
    void start(double sampleRate = rate) {
        SpeakerArrangement stereo = SpeakerArr::kStereo;
        CHECK(processor->setBusArrangements(nullptr, 0, &stereo, 1) == kResultOk);
        ProcessSetup setup{kRealtime, kSample32, maxBlock, sampleRate};
        CHECK(processor->setupProcessing(setup) == kResultOk);
        CHECK(component->activateBus(kAudio, kOutput, 0, true) == kResultOk);
        CHECK(component->activateBus(kEvent, kInput, 0, true) == kResultOk);
        CHECK(component->setActive(true) == kResultOk && processor->setProcessing(true) == kResultOk);
    }
    ~VstSynth() {
        processor->setProcessing(false);
        component->setActive(false);
        // Whatever a check did, the host never saw a begin for an edit already open, an end for none, or a value
        // outside its edit.
        if (handler.nested || handler.stray || handler.outside)
            std::fprintf(stderr, "the host saw %d nested begins, %d stray ends and %d values outside an edit\n",
                         handler.nested, handler.stray, handler.outside);
        CHECK(!handler.nested && !handler.stray && !handler.outside);
        midi->release();
        controller->release();
        processor->release();
        CHECK(component->terminate() == kResultOk);
        component->release();
    }
    ParamID controllerId(int number, int channel = 0) {
        ParamID id = kNoParamId;
        CHECK(midi->getMidiControllerAssignment(0, int16(channel), CtrlNumber(number), id) == kResultTrue);
        return id;
    }
};

void *loadLibrary(const char *path, const char *symbol, bool data) {
#ifdef _WIN32
    (void)data;
    const auto library = LoadLibraryA(path);
    CHECK(library);
    if (std::strcmp(symbol, "GetPluginFactory") == 0) {
        const auto init = reinterpret_cast<bool(PLUGIN_API *)()>(GetProcAddress(library, "InitDll"));
        CHECK(init && init());
    }
    return reinterpret_cast<void *>(GetProcAddress(library, symbol));
#else
    const auto url = CFURLCreateFromFileSystemRepresentation(nullptr, reinterpret_cast<const UInt8 *>(path),
                                                             CFIndex(std::strlen(path)), true);
    CHECK(url);
    const auto bundle = CFBundleCreate(nullptr, url);
    CFRelease(url);
    CHECK(bundle && CFBundleLoadExecutable(bundle));
    const auto key = CFStringCreateWithCString(nullptr, symbol, kCFStringEncodingUTF8);
    void *address =
        data ? CFBundleGetDataPointerForName(bundle, key) : CFBundleGetFunctionPointerForName(bundle, key);
    CFRelease(key);
    if (std::strcmp(symbol, "GetPluginFactory") == 0) {
        const auto entry = reinterpret_cast<bool (*)(CFBundleRef)>(
            CFBundleGetFunctionPointerForName(bundle, CFSTR("bundleEntry")));
        CHECK(entry && entry(bundle));
    }
    return address;
#endif
}
int main(int argc, char **argv) {
    CHECK(argc == 3);
    auto entry = static_cast<const clap_plugin_entry_t *>(loadLibrary(argv[1], "clap_entry", true));
    CHECK(entry && entry->init(argv[1]));
    auto getFactory =
        reinterpret_cast<IPluginFactory *(PLUGIN_API *)()>(loadLibrary(argv[2], "GetPluginFactory", false));
    CHECK(getFactory);
    vstFactory = getFactory();
    CHECK(vstFactory);
    clap_host_t host{CLAP_VERSION,
                     nullptr,
                     "test",
                     "hdslave",
                     "",
                     "1",
                     [](const clap_host_t *, const char *) -> const void * { return nullptr; },
                     [](const clap_host_t *) {},
                     [](const clap_host_t *) {},
                     [](const clap_host_t *) {}};
    auto f = static_cast<const clap_plugin_factory_t *>(entry->get_factory(CLAP_PLUGIN_FACTORY_ID));
    auto p = f->create_plugin(f, &host, "com.hdslave.latenightfm");
    CHECK(p && p->init(p) && p->activate(p, rate, 1, 4096) && p->start_processing(p));
    auto params = static_cast<const clap_plugin_params_t *>(p->get_extension(p, CLAP_EXT_PARAMS));
    auto gui = static_cast<const clap_plugin_gui_t *>(p->get_extension(p, CLAP_EXT_GUI));
    const char *api = nullptr;
    bool floating = false;
    CHECK(gui && gui->get_preferred_api(p, &api, &floating) && gui->create(p, api, false));
    uint32_t width, height;
    CHECK(gui->get_size(p, &width, &height) && width == 780 && height == 285);
    gui->destroy(p);
    std::vector<float> original;
    for (bool express : {false, true}) {
        for (int chunk : {1, 37, 64, 512, 4000}) {
            VstSynth v;
            auto *view = v.controller->createView(ViewType::kEditor);
            CHECK(view);
            ViewRect box{};
            CHECK(view->getSize(&box) == kResultOk && box.getWidth() == 780 && box.getHeight() == 285);
            view->release();
            for (uint32_t i = 0; i < params->count(p); ++i) {
                clap_param_info_t info{};
                CHECK(params->get_info(p, i, &info));
                auto at = v.byName.find(info.name);
                CHECK(at != v.byName.end() && at->second.id == info.id);
                CHECK(std::abs(at->second.defaultNormalizedValue -
                               (info.default_value - info.min_value) / (info.max_value - info.min_value)) <
                      1e-10);
            }
            p->reset(p);
            float peak = 0;
            bool differs = false;
            for (int pos = 0; pos < 32000; pos += chunk) {
                int n = std::min(chunk, 32000 - pos);
                v.events.list.clear();
                v.changes.clear();
                std::vector<clap_event_note_t> notes;
                std::vector<const clap_event_header_t *> headers;
                clap_event_param_value_t depth{};
                clap_event_note_expression_t pressure{};
                if (express && pos == 0) {
                    auto id = v.byName.at("Pressure").id;
                    v.changes.add(id, 0, .75);
                    depth = {{sizeof(depth), 0, 0, CLAP_EVENT_PARAM_VALUE, 0}, id, nullptr, -1, -1, -1, -1, 16};
                    headers.push_back(&depth.header);
                }
                for (int j = 0; j < 4; ++j) {
                    int t = j < 2 ? 7 : 14001;
                    if (t < pos || t >= pos + n)
                        continue;
                    int16_t key = 48 + 7 * (j % 2);
                    Event e{};
                    e.sampleOffset = t - pos;
                    if (j < 2) {
                        e.type = Event::kNoteOnEvent;
                        e.noteOn.pitch = key;
                        e.noteOn.velocity = .75f;
                        e.noteOn.noteId = j;
                    } else {
                        e.type = Event::kNoteOffEvent;
                        e.noteOff.pitch = key;
                        e.noteOff.noteId = j % 2;
                    }
                    v.events.list.push_back(e);
                    notes.push_back({{sizeof(clap_event_note_t), uint32_t(t - pos), 0,
                                      uint16_t(j < 2 ? CLAP_EVENT_NOTE_ON : CLAP_EVENT_NOTE_OFF), 0},
                                     j % 2,
                                     0,
                                     0,
                                     key,
                                     .75});
                }
                for (auto &note : notes)
                    headers.push_back(&note.header);
                if (express && pos <= 1000 && pos + n > 1000) {
                    Event e{};
                    e.type = Event::kPolyPressureEvent;
                    e.sampleOffset = 1000 - pos;
                    e.polyPressure.pitch = 55;
                    e.polyPressure.noteId = 1;
                    e.polyPressure.pressure = .875f;
                    v.events.list.push_back(e);
                    pressure = {{sizeof(pressure), uint32_t(e.sampleOffset), 0, CLAP_EVENT_NOTE_EXPRESSION, 0},
                                CLAP_NOTE_EXPRESSION_PRESSURE,
                                1,
                                0,
                                0,
                                55,
                                .875};
                    headers.push_back(&pressure.header);
                }
                clap_input_events_t in{
                    &headers,
                    [](const clap_input_events_t *l) {
                        return uint32_t(static_cast<decltype(headers) *>(l->ctx)->size());
                    },
                    [](const clap_input_events_t *l, uint32_t i) -> const clap_event_header_t * {
                        return (*static_cast<decltype(headers) *>(l->ctx))[i];
                    }};
                float left[4096], right[4096], vl[4096], vr[4096];
                float *ptr[] = {left, right};
                float *other[] = {vl, vr};
                clap_audio_buffer_t audio{ptr, nullptr, 2, 0, 0};
                clap_process_t block{};
                block.audio_outputs = &audio;
                block.audio_outputs_count = 1;
                block.frames_count = n;
                block.in_events = &in;
                CHECK(p->process(p, &block) != CLAP_PROCESS_ERROR);
                AudioBusBuffers out{};
                out.numChannels = 2;
                out.channelBuffers32 = other;
                ProcessData data{};
                data.numSamples = n;
                data.numOutputs = 1;
                data.outputs = &out;
                data.inputEvents = &v.events;
                data.inputParameterChanges = &v.changes;
                data.outputParameterChanges = &v.outChanges;
                if (chunk == 1 && pos == 14001) {
                    // Hosts can send both releases in a separate call with no audio.
                    data.numSamples = 0;
                    CHECK(v.processor->process(data) == kResultOk);
                    v.events.list.clear();
                    data.numSamples = n;
                }
                CHECK(v.processor->process(data) == kResultOk);
                for (int j = 0; j < n; ++j) {
                    CHECK(left[j] == vl[j] && right[j] == vr[j]);
                    if (!express && chunk == 1)
                        original.push_back(vl[j]);
                    if (original[pos + j] != vl[j]) {
                        CHECK(express && pos + j >= 1000);
                        differs = true;
                    }
                    peak = std::max(peak, std::abs(vl[j]));
                }
            }
            CHECK(peak > .1f && differs == express);
            printf("PASS %d frame CLAP and VST3 stereo match, peak %.5f\n", chunk, peak);
        }
    }
    puts("PASS keyed pressure reaches the addressed voice in CLAP and VST3");
    p->stop_processing(p);
    p->deactivate(p);
    p->destroy(p);
    entry->deinit();
}
