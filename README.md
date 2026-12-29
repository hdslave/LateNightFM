# hdslave Late Night FM 0.2.4

An eight-voice, four-operator FM instrument for DriftOS on the SP-16, MPC Sample with hdslaveOS, and macOS and Windows hosts. It starts on **1991 Bass**. Play a low note softly, strike it hard, then hold it. The bright edge should give way to a round fundamental.

**Window Seat** · Unmute the one-minute demo to hear 1991 Bass at velocities 34 and 65. Late Night FM plays every part, including the drums.

https://github.com/user-attachments/assets/da856baa-5a00-4021-b752-670583672748

**[Download 0.2.4](https://github.com/hdslave/LateNightFM/releases/tag/v0.2.4)**  ·  [SP-16](https://github.com/hdslave/LateNightFM/releases/download/v0.2.4/LateNightFM-0.2.4-SP-16.zip)  ·  [MPC Sample](https://github.com/hdslave/LateNightFM/releases/download/v0.2.4/LateNightFM-0.2.4-MPC-Sample.zip)  ·  [macOS universal](https://github.com/hdslave/LateNightFM/releases/download/v0.2.4/LateNightFM-0.2.4-macOS-universal.zip)  ·  [Windows x64](https://github.com/hdslave/LateNightFM/releases/download/v0.2.4/LateNightFM-0.2.4-Windows-x64.zip)  ·  [SHA-256](https://github.com/hdslave/LateNightFM/releases/download/v0.2.4/SHA256SUMS.txt)

The desktop editions include CLAP and VST3. Testing so far covers software hosts and emulation. Physical SP-16 and MPC Sample checks are still pending.

### Changes in 0.2.4

**1991 Bass** has a rounder soft strike and more pitch movement on held notes. The Pitch control starts at 28. Reload the factory sound to hear the new setting. Saved projects keep their stored Pitch setting.

In algorithm 2, the final two operators retain fractional phase when both use sine waves. Their gains change smoothly between envelope ticks. This reduces the faint whistle behind quiet plucks. The algorithm also has finer velocity scaling on the modulators and a gentle high-frequency roll-off. Repeating the only sounding note keeps the output filter and resampler running through the retrigger. Fast releases now drain the residual output before sleep.

A muted sine carrier stays silent. Ties keep the gain ramp in progress. The VST3 edition accepts releases sent in zero-sample calls. Loading a sound closes the previous gesture before the first automation event.

### Changes in 0.2.1

Hosts register **hdslave Late Night FM** as a separate instrument. Rescan the plug-in folder and add a fresh instance. Keep your previous build for projects and user presets saved with it. The default patch, eight factory sounds and 126 control assignments are unchanged.

The CLAP ID is `com.hdslave.latenightfm` and the factory preset provider is `com.hdslave.latenightfm.presets`. The VST3 class and desktop bundles have their own new IDs. Saved sounds use the `LNFM` tag and the full version 2 layout.

### Changes in 0.2.0

On the SP-16, start on **Play**. The six knobs in DriftOS control **Body**, **Bite**, **Decay**, **Touch**, **Pressure** and **Glide** from left to right. Turn a knob and the diagram above it changes. Try **Pressure +12** for brighter accents. Set **Glide to 52 ms**, tap **Voice** and choose **Legato** to connect overlapping notes. The new [performance guide](docs/performance.md) covers playing, modulation and morphing.

1991 Bass still opens in eight-voice Poly. All eight factory sounds start with the new offsets and modulation depths at zero. Existing automation IDs 0–83 and factory keys are unchanged.

### Changes in 0.1.4

A burst of more than eight notes now keeps the newest eight. Quiet retriggers on adjacent frames work at high sample rates, and CLAP per-note tuning takes effect before the next internal sample. A live panel edit survives a simultaneous host update. Automation resumes when the gesture closes.

The engine now looks up signed operator amplitudes and recalculates only the operators affected by an edit. The default patch, eight factory sounds, panel, parameter IDs and saved sounds from 0.1.3 are unchanged.

### Changes in 0.1.2

The panel has an olive patch display, amber selection lights, a routing diagram and wireframe previews of the operators. The diagrams update as you edit. The synthesis engine, **1991 Bass** default, factory sounds and 84 automation parameters stayed the same in 0.1.2.

### Changes in 0.1.1

**1991 Bass** holds its low notes longer than its high notes. The bright part of the attack fades more quickly as you play up the keyboard. The pitch modulation runs at about 3.31 Hz at the default Speed of 25. The output rolls off the deepest sub-bass below about 23 Hz.

## Play and edit

Selecting a sound replaces the current edits and stops ringing voices. Save the project or a host preset first if you want to keep changes.

### DriftOS on SP-16

![1991 Bass on the DriftOS Classic Play page with six encoder assignments](docs/sp16-play.webp)

Choose a sound from the DriftOS preset strip. The host shows the six parameter names and values under the diagrams. Each page assigns a new set to the encoders. You can also drag a diagram up or right to increase its value and down or left to decrease it. The first movement locks the direction and the control.

- Tap **Tone** to see the algorithm. Tap a numbered node to open that operator’s Pitch page. Tap **Operator** to switch operators while keeping Pitch, Env or Touch selected.
- Tap **Motion** for **LFO**, **Sync** and **B1–B4**. The Sync page includes Morph and its destination. Tap a list item to select it. Tap a waveform to cycle through shapes.
- Turn the selector to browse pages. Press it to jump between Play and your last edit page. Tap the Late Night FM logo to return to Play. Operator and Motion remember their last subpage while the plug-in is open.

![OP3 envelope and the six DriftOS controls](docs/sp16-operator.webp)

### Desktop and MPC Sample

- **Desktop** — Click the arrows beside the sound name to step through the factory sounds. An asterisk marks an edit. Click the tabs and drag the controls up and down. The editor follows host automation. The instrument sends the same signal to both stereo channels.
- **MPC Sample** — Use −/+ for pages. Open PRESETS in hdslaveOS to change sounds. Shift with −/+ controls undo and redo. Turn the wheel to move the focus across both banks of three. Push to edit and push again to finish. The three knobs follow the visible bank. Amber marks under the values show physical knob positions until pickup.

**Desktop opening screen** · Late Night FM 0.2.4 opens on Tone in the Mac CLAP host. The diagram shows which operators feed the output. Select an operator to edit its pitch, envelope and touch response. The SP-16 opens on Play.

![Late Night FM 0.2.4 on macOS with the Tone routing diagram and four operator waveforms](docs/tone.webp)

![MPC panel with the first three controls](docs/mpc.webp)

### Shape 1991 Bass

In algorithm 2, OP4 and OP3 both modulate OP2, which modulates OP1. Amber marks the carriers that reach the output, and pale green marks the modulators. OP1 controls the body of the bass. Turn down **OP4 Level** a few steps to soften the bite. Raise **OP2 Level** to bring out the second harmonic. **OP3 Decay 1** controls how fast its extra edge falls away. Higher rate values move faster. The wireframes illustrate the settings. They stay still while the note plays.

![Desktop OP3 envelope page](docs/envelope.webp)

| Page | Controls and use |
| --- | --- |
| Tone | Algorithm selects one of eight routings. Feedback returns OP4 to itself. Transpose is in semitones, Tune in cents and Bend in semitones. Output sets the final level. |
| LFO | Choose saw, square, triangle or random hold. Speed and Delay set the modulation rate and fade-in. Pitch is the base depth, Wheel adds pitch modulation with CC1 and Tremolo controls operators with AM on. |
| OP1–4 Pitch | Level, coarse ratio, W1–W8 wave, detune, fine and ratio/fixed mode. The desktop wave header reports the combined ratio or fixed frequency. |
| OP1–4 Env | Attack, Decay 1, Level 1, Decay 2, Release and Shift. The first decay moves to Level 1. A second decay of zero holds there. Shift reduces envelope depth while the key is down. |
| OP1–4 Touch | Velocity sensitivity, keyboard rate scaling, keyboard level scaling, AM enable, fixed frequency range and operator enable. Disable individual operators to hear their contribution. |
| Play | Body, Bite, Decay, Touch, Pressure and Glide. These are offsets or performance controls. The operator pages still show your original settings. |
| Voice | Choose Poly, Mono or Legato. Set Retrig, Wheel FM, FM route, Pitch EG and EG time. |
| Motion | Set LFO sync, reset, FM depth and destination. Morph between the current sound and a custom or factory variation. |
| B1–B4 Shape | Edit the custom variation by operator. Each page has Level, Attack, Decay 1, Level 1, Decay 2 and Release. |

There are 21 pages and 126 stepped parameters. The instrument accepts CLAP notes and MIDI, per-note tuning, channel pitch bend, modulation wheel, channel and key pressure, sustain, all sound off, reset controllers and all notes off. Same-key MIDI strikes retrigger. Distinct CLAP note ids can overlap. For simultaneous strikes on the same key and note ID, the louder strike wins. When all eight voices are busy, the allocator takes a release tail first, then a pedal-held note, then a key still held down. The oldest note in each group goes first.

**Factory sounds** include 1991 Bass, Copper Tines, Night Glass, Soft Current, Cable Pluck, Sub Station, Hollow Reed and Pure Sine. The last one is a simple starting point for programming.

## Sound model

1991 Bass uses the settings of **C15 Lately Bass** from the [TX81Z factory bank archive](https://refacedx.martintarenskeen.nl/Reface-TX81Z.html). These are the starting values, in front-panel operator order. Feedback is 7 and transpose is −12.

| Operator | Ratio | Wave | Level | Detune | Attack | Decay 1 | Level 1 | Decay 2 | Release | Velocity |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| 1 | 0.50 | 1 | 99 | 0 | 31 | 9 | 0 | 0 | 8 | 0 |
| 2 | 0.50 | 1 | 74 | 0 | 31 | 9 | 0 | 0 | 8 | 1 |
| 3 | 1.00 | 5 | 71 | −3 | 31 | 17 | 0 | 0 | 8 | 1 |
| 4 | 1.00 | 1 | 79 | 0 | 31 | 16 | 3 | 7 | 8 | 3 |

The [owner's manual](https://www.patchmanmusic.com/manuals/TX81z_E-UM_HiQ.pdf) describes the eight algorithms, wave choices, editing and envelopes. The model also draws on [operator level and velocity observations](https://nornand.hatenablog.com/entry/2020/11/21/201911), [waveform analysis](https://wave.hatenablog.com/entry/2021/09/12/234500) and the [service manual](https://mgregory22.me/tx81z/files/Yamaha_TX81Z_ServiceManual.pdf#page=30).

The engine runs the feedback loop at 3,579,545 / 64 Hz. Each operator uses a 32-bit accumulator with a 20-bit phase step, 1,024 phase addresses, logarithmic attenuation and an exponential lookup. Two previous samples feed OP4. Envelope rates are averaged over 16 internal samples. Linear interpolation converts the result to the host sample rate.

### What was measured

For 0.2.4 we compared the default patch with two recorded TX81Z velocity sweeps. One fixed gain per instrument matched the reference groove. On the two passes estimated at velocity 34, the plug-in played about 0.15 and 0.06 dB quieter. The RMS difference in the relative levels of the first eight harmonics was 0.21 dB across the two phrases. We used a 200 ms Hann window per strike, normalized the first 16 partials together, then averaged each partial in dB over the phrase. These figures describe the recording used for tuning. The velocities are inferred from the audio.

#### Earlier held-note measurements

For the keyboard and velocity comparison, we used the original note files in [PatchArena’s LatelyBass set](https://patcharena.com/downloads/comment.php?dlid=1006), without sampler filters, sample looping or effects. We compared 21 pitches from MIDI 36 to 96 in three layers. The synth used velocities 43, 85 and 127. Only the sampled layer ranges are known. An [isolated C3 note](https://freewavesamples.com/yamaha-tx81z-lately-bass-c3) provides a separate check.

A second [hardware sampling session](https://www.reddit.com/r/synthesizers/comments/lc97vm/i_liked_the_lately_bass_patch_from_the_yamaha/) covers 61 keys at nine velocity layers. Using the file labels as velocities, mean harmonic error fell from 3.15 to 0.96 dB and decay error from 2.20 to 0.20 dB compared with 0.1.0. Soft strikes remain the least certain because the source MIDI velocities are unconfirmed. On the separate C3 check the harmonic error rose from 0.355 to 0.404 dB.

We measured the first eight harmonics in nine windows from the attack to 1.5 seconds. We normalized each window to its strongest partial and averaged absolute errors for reference partials within 35 dB of the peak. Decay error uses the change in RMS level from the first window. These comparisons cover held notes on the default patch. The plug-in contains no recordings.

The measurements support a common pitch-dependent envelope clock for carriers and modulators. The 0.1.0 carrier-only correction is gone. Rate scale 1 steps once an octave. A shorter phase step and revised detune bring the pitch of the low notes closer to the recordings. The modulation rate uses interpolation between [measured LFO register values](https://nornand.hatenablog.com/entry/2020/11/25/171659). The output filter is an estimate from the ratio between the fundamental and the second harmonic. It may include the effect of the recording chain.

Velocity between measured points, key scaling, pitch and amplitude modulation depth, fine tuning, fixed frequencies, feedback and envelope timing remain approximations. The output includes level smoothing, a short voice replacement fade and a soft peak limit. The instrument omits the DAC noise model, performance multitimbrality, SysEx loading and sample playback.

## Cost and test coverage

The engine precomputes its tables at activation and reserves all voices in the instance. The 1 KiB amplitude table stores both polarities so that the sample loop can combine waveform and envelope attenuation in a single addition. The render loop uses fixed storage and lookup tables. A single playing voice bypasses the scan of the other seven slots. Level and envelope sweeps reuse frequency and velocity calculations. Morphing updates one set of operators and the engine skips FM modulation routing when its depths are zero. The engine clears silent spans in bulk and requests sleep after voices, filter tails and pending edits clear. A sample-accurate event can start a note within a block. Operator control changes take effect on the next internal control tick.

Run `tools/bench.sh` to profile 128-frame calls at 48 kHz in the MPC profiler image. Counts include the small host loop and subtract a zero-block run. The workloads cover idle, bass, eight voices, forced stealing and OP2 Level automation. These counts cannot establish a real device's audio deadline margin.

Measured with Callgrind on the AArch64 build, 768 blocks per case, using the supplied benchmark. These are instructions executed per block including the test harness.

| Idle | 1991 Bass, one note | Eight voices | Voice stealing | Eight voices with 16 OP2 edits per block |
| ---: | ---: | ---: | ---: | ---: |
| 2,128 | 36,711 | 190,632 | 199,313 | 200,429 |

The tests check quiet plucks for high-frequency noise during the note and release. They measure repeated-note continuity, the attack across four velocities and the level drop at five pitches after 1.5 seconds. They also check block boundaries, high-rate retriggers, tuning at note onset, parameter text, factory sounds, voice stealing, sustain, note IDs, controller resets, state, output bounds, competing panel and host edits, rejected edit events and panel navigation. Additional cases cover pressure targeting, pitch attack, overlapping and detached slides, ties, returning to held notes, tempo jumps and jitter, morph sweeps, zero-length VST3 releases and recall of saved LNFM v2 pitch settings. Platform fingerprints are separate because floating-point evaluation can differ across toolchains.

## Installation

| Target | File and location |
| --- | --- |
| DriftOS on SP-16 | Put the unopened SP-16 ZIP in `updates/` on a DriftOS stick and restart, or copy `LateNightFM.clap` into `Plugins/` by hand. Choose hdslave Late Night FM on a plug-in instrument track. |
| MPC Sample with hdslaveOS | Use the AArch64 MPC build as `Melodee/Plugins/hdslave/hdslave Late Night FM.clap` on the card. |
| macOS 11+ | Copy the complete universal bundles into `~/Library/Audio/Plug-Ins/CLAP/` or `~/Library/Audio/Plug-Ins/VST3/`. These bundles are ad hoc signed and have no Apple notarization. |
| Windows x64 | Put the CLAP file in `%COMMONPROGRAMFILES%\\CLAP` or the complete VST3 directory in `%COMMONPROGRAMFILES%\\VST3`. |

Rescan the instrument list in the host. The two hardware editions share the plug-in id, so keep only the matching binary on each device.

## Building

The SP-16 toolchain image provides the ARM compiler, sysroot, glibc checker and QEMU. The MPC uses the Melodee builder and profiler images. Set DOCKER_CONTEXT to the context holding these images.

```sh
./build.sh sp16-test
./build.sh test sanitize
tools/bench.sh
```

The hardware builds write build/LateNightFM-sp16.clap and build/LateNightFM.clap. Tests also produce WAVs, panel captures and fingerprints. Each demo plays MIDI keys 60 and 48 at velocities 48, 96 and 127, with complete releases. The headless integration script tools/driftos-test.sh runs in a DriftOS host container with the project at /work and a matching headless build mounted at /drift.

For desktop builds use CMake 3.27+, Ninja and an Apple or MinGW-w64 compiler. The VST3 bridge fetches pinned sources on the first build. Use `-DLATENIGHTFM_BUILD_VST3=OFF` for a CLAP-only build.

```sh
cmake -S . -B build/mac -G Ninja -DCMAKE_BUILD_TYPE=Release \
    '-DCMAKE_OSX_ARCHITECTURES=arm64;x86_64' -DCMAKE_OSX_DEPLOYMENT_TARGET=11.0
cmake --build build/mac --target LateNightFM LateNightFMVST3 format-test
build/mac/format-test "$PWD/build/mac/clap/LateNightFM.clap" "$PWD/build/mac/vst3/LateNightFM.vst3"

cmake -S . -B build/win -G Ninja -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_TOOLCHAIN_FILE=cmake/mingw-x64.cmake -DCMAKE_MODULE_LINKER_FLAGS=-static
cmake --build build/win --target LateNightFM LateNightFMVST3 format-test
```

After signing both macOS bundles, run `python3 -B tools/package.py` to build and check all four local ZIPs. For one edition use `--target sp16`, `mpc`, `mac` or `win`. The SP-16 ZIP contains `LateNightFM.clap`, a launcher manifest (`package.txt`) and `LICENSES.txt`.

See the [license](LICENSE.txt) and [third-party notices](THIRD_PARTY.md).
