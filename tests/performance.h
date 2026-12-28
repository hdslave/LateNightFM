// Exercise the loaded binary through the same public CLAP calls as the host.
static void testPerformance(const clap_plugin_preset_load_t *presets, const clap_plugin_params_t *params,
                            const clap_plugin_state_t *state) {
    auto factory = [&]() {
        assert(presets->from_location(p, CLAP_PRESET_DISCOVERY_LOCATION_PLUGIN, nullptr, presetTable[0].key));
    };
    auto play = [&](Events &ev, int chunk = 64) {
        factory();
        return render(ev, 12288, chunk);
    };
    auto check = [&](Events &ev) {
        auto a = play(ev);
        for (int n : {1, 37, 128, 4096})
            assert(a == play(ev, n));
        assert(peak(a) > .01f);
        return a;
    };
    auto hit = [](Events &e) { e.note(0, CLAP_EVENT_NOTE_ON, 55, .76, 42); };
    Events base;
    hit(base);
    auto ref = check(base);

    Events keyed, channel, midi, unrelated, off;
    for (auto e : {&keyed, &channel, &midi, &unrelated, &off}) {
        if (e != &off)
            e->param(0, Pressure, 16);
        hit(*e);
    }
    keyed.pressure(317, 55, 42, 0, 1);
    channel.midi(317, 0xd0, 127, 0);
    midi.midi(317, 0xa0, 55, 127);
    unrelated.pressure(317, 55, 9, 0, 1);
    unrelated.midi(317, 0xd1, 127, 0);
    off.midi(317, 0xd0, 127, 0);
    auto squeezed = check(keyed);
    assert(squeezed != ref && std::equal(ref.begin(), ref.begin() + 317, squeezed.begin()));
    assert(play(channel) == squeezed && play(midi) == squeezed && play(unrelated) == ref && play(off) == ref);
    keyed.midi(500, 0xd0, 0, 0);
    assert(play(keyed) == squeezed);
    keyed.midi(1500, 0xb0, 121, 0);
    assert(play(keyed) != squeezed);
    Events clear;
    clear.param(0, Pressure, 16);
    hit(clear);
    clear.pressure(0, 55, 42, 0, 1);
    clear.pressure(0, -1, -1, 0, 0);
    assert(play(clear) == ref);
    // Mod wheel can drive the same depth independently of pitch.
    Events wheel;
    wheel.param(0, Wheel, 0);
    wheel.param(0, WheelTone, 16);
    hit(wheel);
    wheel.midi(317, 0xb0, 1, 127);
    assert(play(wheel) == squeezed);
    for (int id : {Body, Bite, EdgeDecay, Touch, PitchEnv, LfoTone}) {
        Events macro;
        macro.param(0, id, id == Touch ? 3 : id == Body ? -8 : 9);
        hit(macro);
        assert(check(macro) != ref);
    }
    // Endpoint at B is identical to directly programming its levels and envelopes.
    for (int source : {0, 2, 5}) {
        Events blend, manual;
        blend.param(0, MorphTo, source);
        blend.param(0, Morph, 100);
        for (int n = 1; n <= 4; n++)
            for (int j = 0; j < 6; j++) {
                int fieldId = op(n, blendFields[j]);
                manual.param(0, fieldId, source ? presetTable[source - 1].data[fieldId] : bass[bField(n, j)]);
            }
        hit(blend);
        hit(manual);
        auto b = check(blend);
        assert(b == play(manual) && b != ref);
    }
    Events sweep;
    hit(sweep);
    for (int i = 1; i <= 100; i++)
        sweep.param(60 * i, Morph, i);
    sweep.param(7000, bField(1), 70);
    sweep.param(8000, Morph, 0);
    assert(check(sweep) != ref);
    Events arp, legato, plucked, glide;
    for (auto e : {&arp, &legato, &plucked, &glide}) {
        e->param(0, Mode, e == &arp ? 1 : 2);
        if (e == &plucked)
            e->param(0, Retrigger, 1);
        if (e == &glide)
            e->param(0, Glide, 13);
        hit(*e);
        e->note(1500, CLAP_EVENT_NOTE_ON, 67, .81, 43);
        e->note(3100, CLAP_EVENT_NOTE_OFF, 67, 0, 43);
        e->note(7200, CLAP_EVENT_NOTE_CHOKE, -1, 0, -1, -1);
    }
    auto connected = check(legato);
    auto picked = check(plucked);
    assert(picked == check(arp) && connected != picked && check(glide) != connected);
    assert(peak(connected, 4200) > .02 && peak(connected, 7200) == 0);
    std::vector<int> finished;
    endedNotes = &finished;
    play(legato);
    endedNotes = nullptr;
    assert((finished == std::vector<int>{43, 42}));
    Events bypass;
    bypass.param(0, Mode, 2);
    bypass.param(0, Glide, 25);
    hit(bypass);
    bypass.note(900, CLAP_EVENT_NOTE_OFF, 55, 0, 42);
    bypass.note(1200, CLAP_EVENT_NOTE_ON, 67, .81, 43);
    auto detached = check(bypass);
    bypass.list[1].param.value = 0;
    assert(detached == play(bypass));
    // The MPC emits CC68 plus CC84 for ties and just CC84 for a slide.
    auto line = [&](int mode, bool tie, bool source, int glide) {
        Events e;
        e.param(0, Mode, mode);
        e.param(0, Glide, glide);
        e.midi(0, 0x90, 55, 100);
        if (tie)
            e.midi(1500, 0xb0, 68, 127);
        if (source)
            e.midi(1500, 0xb0, 84, 55);
        e.midi(1500, 0x90, 67, 96);
        e.midi(1500, 0x80, 55, 0);
        if (tie)
            e.midi(1500, 0xb0, 68, 0);
        return check(e);
    };
    auto tie = line(1, true, true, 13);
    auto slide = line(1, false, true, 13);
    assert(tie == line(2, false, false, 0) && slide == line(2, false, false, 13) && tie != slide);
    Events duplicate;
    duplicate.param(0, Mode, 2);
    duplicate.midi(0, 0x90, 60, 120);
    duplicate.midi(0, 0x90, 64, 90);
    duplicate.midi(0, 0x90, 60, 30);
    duplicate.midi(1520, 0x80, 64, 0);
    auto strong = check(duplicate);
    duplicate.list.erase(duplicate.list.begin() + 3);
    assert(strong == play(duplicate));
    Events decay;
    decay.param(0, Mode, 2);
    decay.param(0, op(1, Decay), 31);
    hit(decay);
    decay.note(100, CLAP_EVENT_NOTE_ON, 67, .81, 43);
    decay.note(4000, CLAP_EVENT_NOTE_OFF, 67, 0, 43);
    auto wake = check(decay);
    assert(peak(Stereo(wake.begin() + 2000, wake.begin() + 4000)) == 0 && peak(wake, 4000) > .01);
    Events random;
    random.param(0, Shape, 3);
    random.param(0, LfoReset, 1);
    random.param(0, Speed, 0);
    hit(random);
    auto dry = check(random);
    random.param(0, LfoTone, 16);
    assert(check(random) != dry);
    Events tempoA, tempoB;
    for (auto e : {&tempoA, &tempoB}) {
        e->param(0, Sync, 7);
        e->param(0, LfoTone, 18);
        e->param(0, LfoReset, 2);
        e->tempo(0, e == &tempoA ? 90 : 140, .25);
        hit(*e);
        e->tempo(4500, 130, 2.1);
    }
    assert(check(tempoA) != check(tempoB));
    auto timeline = [&](bool jitter, bool seek) {
        factory();
        p->reset(p);
        Events voice;
        voice.param(0, Sync, 7);
        voice.param(0, LfoTone, 18);
        voice.param(0, LfoReset, 2);
        hit(voice);
        Stereo audio(8192), right(8192);
        for (int i = 0; i < 8192; i += 128) {
            Events tr;
            double beat = .25 + i * 2. / 44100;
            if (jitter && i)
                beat += i % 256 ? .0021 : -.0021;
            if (seek && i >= 4096)
                beat += .5;
            tr.tempo(0, 120, beat);
            block(voice, audio.data() + i, right.data() + i, 128, &tr.list.front().transport);
            voice.list.clear();
        }
        return audio;
    };
    auto steady = timeline(false, false);
    assert(steady == timeline(true, false) && steady != timeline(true, true));
    // Explicit v1 bytes exercise short reads and migration without a v2 round trip.
    Stream old;
    old.bytes = {'L', 'N', 'T', 'G', 1, 0};
    for (int i = 0; i < Original; i++)
        old.bytes.push_back(uint8_t(bass[i] + 112));
    assert(state->load(p, &old.in));
    assert(render(base, 12288) == ref);
    Events edits;
    for (int i = Original; i < Count; i++)
        edits.param(0, i, spec(i).hi);
    params->flush(p, &edits.in, &output);
    Stream saved, again;
    assert(state->save(p, &saved.out) && saved.bytes.size() == 6 + Count);
    factory();
    assert(state->load(p, &saved.in) && state->save(p, &again.out) && saved.bytes == again.bytes);
    for (int i = Original; i < Count; i++) {
        double v;
        assert(params->get_value(p, i, &v) && v == spec(i).hi);
    }
    saved.pos = 0;
    saved.bytes.back() = 255;
    assert(!state->load(p, &saved.in));
    puts("PASS pressure, wheel, macros, note stack, pitch, glide, synced LFO, morph and v1 migration");
}
