# Where to take Late Night next

Start with **pressure to brightness** and **fingered glide**. Both change the way a player can shape a phrase. The first lets the player open up a held note. The second lets a bassist connect notes while keeping the next detached hit short and sharp. These are proposals for editions after 0.1.4.

## 1. Give the player control after the attack

1991 Bass already responds strongly to how hard a note starts. OP1 carries the fundamental, OP2 supplies much of the second harmonic, and OP4 adds bite. The wheel currently adds pitch modulation. There is no pressure response.

Add a bipolar brightness depth for pressure and an independent wheel depth. Start with OP2 and a smaller amount of OP4. Leave OP1 alone. Try a soft ghost note, a hard accent, then a held note with a slow squeeze. The third note should grow brighter and settle again without another attack. Let other sounds choose their own target operators.

- Support channel pressure and keyed pressure over MIDI, plus CLAP pressure addressed by note ID, channel or key. Give keyed pressure precedence for that note. Clear it on reuse and reset.
- On SP-16, test the channel path with a pad and the keyed path with an external controller. Offer a knob for hosts and players without pressure. Check the desktop wrapper separately before promising per-note control in VST3.
- Smooth offsets at the existing control rate. Keep the base levels, preset and automation untouched. A zero depth should leave the audio identical.

## 2. Connect selected notes

Add Poly, Mono and Legato. In Legato, overlap two keys to slide and keep the envelopes running. Leave a gap to get a fresh transient. Offer a retrigger option so slides can also keep the pluck. Start around 50 ms, with zero for an immediate pitch change.

Track held keys in a fixed array. Give the last key priority, return to the previous held key on release and respect sustain. Slide in semitones, keeping fixed-frequency operators fixed. Test repeated keys, overlapping note IDs, bends during a slide, pedal release and panic. For MPC, also exercise the sequencer’s legato and portamento messages.

## 3. Put the useful knobs on one page

Give the six SP-16 encoders one **Play** page. On MPC, split it into the same two banks of three. Start with these assignments for 1991 Bass.

| Control | What to hear |
| --- | --- |
| Body | Balance the low fundamental with OP1. |
| Bite | Move OP2 and OP4 together, with a smaller change on OP4. |
| Decay | Change how long OP3 and OP4 keep the attack bright. |
| Touch | Adjust the difference between ghost notes and accents. |
| Pressure | Set how far a squeeze opens the sound. |
| Glide | Set the time between pitches in either mono mode. |

Use offsets from the patch and smooth level changes. Keep the stored operator values visible. Record a pass of Bite and Decay against a repeating phrase, reload it and verify the live movement survives.

## 4. Add movement without a second engine

Try a short bipolar pitch envelope for an initial snap, then a tempo-synced LFO with retrigger and a modulator-level destination. A small dip or lift in the first 10–50 ms should change the attack while the body stays in tune. Check host tempo changes, stopped playback and missing transport. Keep the existing free-running mode.

For later exploration, morph compatible levels and envelopes between two variations of one patch. Keep the routing, waveforms and fixed/ratio modes constant during a sweep. That keeps one four-operator voice per note. Leave doubling, reverb and long delays to host effects until the hardware budget is known.

## Protect the starting sound

Keep 1991 Bass in slot one, the existing eight-voice mode, parameter IDs 0–83 and the current velocity response. Append new controls. Read existing LNTG version 1 states with the additions neutral. Verify the old fingerprints and groove with every addition off. Then test eight voices with pressure sweeps, overlapping slides, rapid edits, voice replacement and the panel open. Check adjacent callbacks and the complete host mix on the device.
