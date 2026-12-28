# Playing Late Night FM

Start on **1991 Bass**. On the SP-16, **Play** opens first. The six DriftOS knobs below the diagrams follow the table from left to right. Press the selector to switch between Play and your last edit page. On desktop, click **Play** in the top strip. On MPC Sample, use −/+ to reach Play, then turn the wheel to move between its two banks. All six controls can be automated. Selecting a factory patch restores its original settings and stops any ringing voices.

## Shape a phrase

| Play control | Try it | What changes |
| --- | --- | --- |
| Body | Turn down to −4 | Trims OP1. Its level on 1991 Bass is already 99, so positive settings only help when OP1 has headroom. |
| Bite | Raise to +6 for the accent | Adds six level steps to OP2 and three to OP4. Turn down to mellow the phrase. |
| Decay | Raise to +4 | Extends the bright part of the attack by lowering the first decay rates on OP3 and OP4. A rate of zero holds the peak. |
| Touch | Raise by 1, then alternate gentle and hard hits | Changes velocity sensitivity on OP2, OP3 and OP4. Negative values narrow the difference. |
| Pressure | Set +12 and squeeze a held note | Adds brightness after the initial strike. Negative depths darken the note. |
| Glide | Set 52 ms, then choose Legato | Overlap notes to slide. Release before the next note for a clean attack. The range is 0–500 ms in 4 ms steps. |

![Desktop Play controls](play.webp)

## Play one line

![Desktop Voice page](voice.webp)

**Poly** gives you eight voices. **Mono** plays one pitch at a time, retriggers ordinary strikes and can glide between detached notes. **Legato** carries the envelopes across overlapping keys. Turn **Retrig** on to hear the attack on a connected slide. Switching modes clears the playing notes.

The newest held key wins. Release it to return to the previous key with its own velocity, tuning and pressure. Sustain holds the final release until pedal up. On MPC, a sequencer tie (CC68 with CC84) changes pitch immediately. A slide (CC84 alone with overlapping notes) uses the Glide time. Retrig also applies to these connections.

For a sharper transient, set **Pitch EG +3** and **EG time 25 ms**. The pitch falls three semitones to the played note. Try −2 to scoop up into it. Amount runs from −24 to +24 semitones and time from 5 to 600 ms. Fixed-frequency operators keep their tuning through pitch envelopes and slides.

## Open up held notes

On **1991 Bass**, start with LFO Speed 25 and Pitch 28. Hold a low note, then turn Pitch down to 7 for the subtler movement of 0.2.1. Set Pitch and Wheel to zero for a steady note.

Set **Pressure** on Play and **Wheel FM** on Voice independently. Both use **FM route**. With a wheel and no pressure controller, try Wheel FM +12. Set Wheel on the original LFO page to zero to remove the wheel’s vibrato contribution. With neither controller, automate Bite.

- **2+4** sends full depth to OP2 and half to OP4. **Mods** follows the selected algorithm and targets only its modulators. Algorithm 8 has none.
- **OP1** through **OP4** address a single operator. **All** includes carriers, so watch your levels.
- MIDI channel pressure applies until changed or reset. MIDI key pressure, CLAP note pressure and VST3 poly pressure take priority for the addressed note. Replaying a key clears its old pressure. CC121 resets controllers. Host and controller support determine which messages reach the plug-in.

## Move with the beat

On the SP-16, tap **Motion** and select **Sync**. On desktop, open the Motion page.

![Sync and morph controls in DriftOS](sp16-motion.webp)

![Desktop Motion page](motion.webp)

Try **Sync 1/8**, **Reset Song**, **LFO FM +6** and **LFO dest 2+4**. The original LFO page still sets the shape, fade-in, pitch depth and tremolo. Free uses Speed. Synced divisions range from 1/32 to four bars, counting four quarter notes per bar. T means triplet and D means dotted.

The LFO is shared. **Phrase** restarts after silence. **Key** restarts it for all voices at each strike. **Song** aligns synced cycles to the playing transport. Without a beat timeline it estimates position from elapsed playback. When stopped it runs from the start of the phrase. Tempo defaults to 120 BPM until the host supplies one.

## Morph without doubling the voices

1. Keep **Morph to** on **Custom**. Turn **Morph** toward 100% to hear a brighter variation of 1991 Bass.
2. Open **B2**. Set Level to 80 and Decay 1 to 7. The B pages always edit Custom, even when a factory destination is active.
3. Sweep Morph back to 0%. Record that sweep or set a different value on each accent. A new strike makes attack changes easiest to hear.
4. Choose a factory name under Morph to for another set of levels and envelopes. Return to Custom to hear your stored B settings again.

A is your current operator programming. B supplies just the four levels and five envelope fields per operator. The engine interpolates these values, rounds to operator steps and then applies the Play offsets. The algorithm, ratios, waveforms, tuning and fixed modes stay on A. Both endpoints use a single four-operator voice per note.

The project saves the controls and custom variation together. To hear your original operator programming, set Morph to 0% and clear the Play offsets and extra modulation depths. To restore the exact factory sound, select 1991 Bass again after saving any edits.
