// Linux headless integration test using the same DriftOS libraries as the sampler.
#include "base/rt/RealtimeContract.h"
#include "engine/BlockContext.h"
#include "plugin/clap/DsoRegistry.h"
#include "plugin/clap/Instance.h"
#include "plugin/clap/PluginScreen.h"
#include "plugin/clap/RemoteControls.h"
#include "png.h"
#include "../src/params.h"
#include <array>
#include <cassert>
#include <cmath>
#include <cstdio>
#include <vector>
int main() {
    using namespace plugin::clap;
    DsoRegistry reg;
    auto made =
        Instance::create(reg, "/work/build/LateNightFM-preview.clap", "com.hdslave.latenightfm", Role::Instrument);
    assert(made);
    auto &i = *made.value();
    assert(i.activate(44100.0));
    PluginScreen screen(i);
    RemoteControls rc(i);
    assert(screen.open() && screen.version() == 2);
    assert(rc.pageCount() == latenightfm::Pages && i.canLoadPresets());
    engine::BlockContext ctx{};
    ctx.playing = true;
    ctx.bpm = 130;
    float peak = 0;
    int id = 0;
    auto block = [&](int strike = 0) {
        base::rt::ScopedRealtimeThread rt;
        for (int k = 0; k < strike; ++k) {
            engine::notes::NoteEvent e{};
            e.frame = 7;
            e.kind = engine::notes::NoteKind::On;
            e.key = 48 + k;
            e.semitones = k - 12;
            e.velocity = 112;
            e.noteId = ++id;
            i.pushNote(e);
        }
        float l[64]{}, r[64]{};
        ctx.ppqEnd = ctx.ppqStart + 64 * ctx.bpm / 44100 / 60;
        i.process(ctx, nullptr, nullptr, l, r);
        for (int j = 0; j < 64; ++j) {
            assert(std::isfinite(l[j]) && l[j] == r[j] && std::abs(l[j]) <= 1);
            peak = std::max(peak, std::abs(l[j]));
        }
        ++ctx.blockIndex;
        ctx.ppqStart = ctx.ppqEnd;
    };
    for (int b = 0; b < 256; ++b)
        block(b == 0);
    i.idle(400);
    rc.idle(400);
    assert(peak > .05);
    assert(rc.pageIndex() == latenightfm::PlayPage);
    assert(!screen.frame(400).empty());
    assert(writePng("build/driftos.png", screen.pixels(), screen.width(), screen.height(), screen.stride()));
    // Exercise pressure through DriftOS's mixed CLAP note and MIDI controller path.
    using engine::notes::NoteKind;
    auto squeeze = [&](NoteKind kind, int key) {
        std::array<float, 2048> audio{};
        base::rt::ScopedRealtimeThread rt;
        i.resetNow();
        engine::notes::NoteEvent clear{};
        clear.kind = NoteKind::Cc;
        clear.key = 121;
        i.pushNote(clear);
        for (int b = 0; b < 32; ++b) {
            engine::notes::NoteEvent e{};
            // DriftOS resolves note pitch from semitones relative to 60.
            // Poly pressure uses the MIDI key field directly.
            e.key = 48;
            e.semitones = -12;
            e.noteId = id + 1;
            if (!b) {
                e.kind = NoteKind::On;
                e.velocity = 88;
                i.pushNote(e);
            } else if (b == 4) {
                e.kind = kind;
                e.noteId = engine::notes::kNoNote;
                e.key = key;
                e.value = 1.f;
                e.velocity = 127;
                i.pushNote(e);
            } else if (b == 31) {
                e.kind = NoteKind::Choke;
                i.pushNote(e);
            }
            float right[64]{};
            ctx.ppqEnd = ctx.ppqStart + 64 * ctx.bpm / 44100 / 60;
            i.process(ctx, nullptr, nullptr, audio.data() + 64 * b, right);
            ++ctx.blockIndex;
            ctx.ppqStart = ctx.ppqEnd;
        }
        ++id;
        return audio;
    };
    auto dropped = i.droppedEvents();
    assert(i.setValue(latenightfm::Pressure, 12));
    block();
    auto keyed = squeeze(NoteKind::PolyPressure, 48);
    auto channel = squeeze(NoteKind::Pressure, 48);
    auto other = squeeze(NoteKind::PolyPressure, 51);
    assert(keyed == channel && keyed != other);
    assert(i.setValue(latenightfm::Pressure, 0));
    block();
    assert(squeeze(NoteKind::Pressure, 48) == other);
    assert(i.droppedEvents() == dropped);
    std::puts("PASS DriftOS pressure, key selection, neutral depth and event delivery");
    for (int page = 0; page < latenightfm::Pages; ++page) {
        int now = 500 + 100 * page;
        auto tap = [&](int x, int y) {
            assert(screen.touch(0, x, y));
            screen.releaseTouch();
        };
        if (page == 0)
            tap(320, 14);
        else if (page == latenightfm::PlayPage)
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
        i.idle(now);
        rc.idle(now);
        screen.frame(now);
        assert(rc.pageIndex() == page);
        for (int j = 0; j < 6; ++j)
            assert(rc.paramFor(j, false) && rc.paramFor(j, false)->id == unsigned(6 * page + j));
    }
    assert(rc.turn(0, false, 2, 2700));
    block();
    i.idle(2750);
    rc.endGestures();
    block();
    auto state = i.saveState();
    assert(state && !state.value().empty());
    assert(i.loadPreset(1, "", "copper"));
    block(4);
    i.idle(2800);
    assert(i.loadState(state.value()));
    block(1);
    for (int b = 0; b < 6000; ++b) {
        if (!(b % 19))
            assert(i.setValue(latenightfm::op(2), 55 + b % 40));
        block(b % 32 == 0 ? 8 : 0);
        if (!(b % 24)) {
            i.idle(2900 + b * 2);
            screen.frame(2200 + b * 2);
        }
    }
    std::printf("DriftOS v%d panel %dx%d, %d pages, %zu params, state %zu, peak %.5f\n", screen.version(),
                screen.width(), screen.height(), int(rc.pageCount()), i.params().size(), state.value().size(),
                peak);
    screen.close();
    for (int n = 0; n < 8 && !i.detach(); ++n)
        block();
}
