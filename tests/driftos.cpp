// Linux headless integration test using the same DriftOS libraries as the sampler.
#include "base/rt/RealtimeContract.h"
#include "engine/BlockContext.h"
#include "plugin/clap/DsoRegistry.h"
#include "plugin/clap/Instance.h"
#include "plugin/clap/PluginScreen.h"
#include "plugin/clap/RemoteControls.h"
#include "png.h"
#include "../src/params.h"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <vector>
int main() {
    using namespace plugin::clap;
    DsoRegistry reg;
    auto made =
        Instance::create(reg, "/work/build/LateNight-preview.clap", "com.hdslave.latenight", Role::Instrument);
    assert(made);
    auto &i = *made.value();
    assert(i.activate(44100.0));
    PluginScreen screen(i);
    RemoteControls rc(i);
    assert(screen.open() && screen.version() == 2);
    assert(rc.pageCount() == latenight::Pages && i.canLoadPresets());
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
    assert(!screen.frame(400).empty());
    assert(writePng("build/driftos.png", screen.pixels(), screen.width(), screen.height(), screen.stride()));
    for (int page = 0; page < latenight::Pages; ++page) {
        int now = 500 + 100 * page;
        int column = page < 2 ? page : 2 + (page - 2) / 3;
        assert(screen.touch(0, 65 + column * 130, 267));
        screen.releaseTouch();
        if (page >= 2) {
            assert(screen.touch(0, 484 + 114 * ((page - 2) % 3), 85));
            screen.releaseTouch();
        }
        i.idle(now);
        rc.idle(now);
        screen.frame(now);
        assert(rc.pageIndex() == page);
        for (int j = 0; j < 6; ++j)
            assert(rc.paramFor(j, false));
    }
    assert(rc.turn(0, false, 2, 2000));
    block();
    i.idle(2050);
    rc.endGestures();
    block();
    auto state = i.saveState();
    assert(state && !state.value().empty());
    assert(i.loadPreset(1, "", "copper"));
    block(4);
    i.idle(2100);
    assert(i.loadState(state.value()));
    block(1);
    for (int b = 0; b < 6000; ++b) {
        if (!(b % 19))
            assert(i.setValue(latenight::op(2), 55 + b % 40));
        block(b % 32 == 0 ? 8 : 0);
        if (!(b % 24)) {
            i.idle(2200 + b * 2);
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
