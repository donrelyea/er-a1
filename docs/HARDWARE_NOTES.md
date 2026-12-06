# Reference instrument

These notes are the research behind ER-A1. They summarize published descriptions
of a 1999 two-part analog-modeling groovebox, then record how this plugin uses
that research. They are not a copy of any manual or review.

Not affiliated with, endorsed by, or sponsored by Korg Inc. Korg and Electribe
are trademarks of their respective owners.

## Sources

- Owner's manual for the 1999 instrument (Korg Inc.). Public copies used for
  this research: a PDF hosted at thesnowfields.com and the scan on the Internet
  Archive titled "Electribe EA 1 Manual". The manual is the source for the
  voice layout, effect behaviour, pattern data, and MIDI channel layout.
- Chris Carter, review of that instrument and its rhythm sibling, *Sound On
  Sound*, July 1999. This is the contemporary listening account: no LFO, a
  gated amp with a click on each new note, a resonant low-pass that can
  self-oscillate, and a decimator that sounds downsampled.
- Edward d-tech, "Korg DSP Chips" (dtech.lv). The page lists a TI TMS57070FFT
  in this instrument's generation, and the same chip family in the Z1. No
  voice microcode from that chip has been published, so ER-A1 is a behavioural
  model rather than a disassembly.
- A short 2003 Synthtopia note, used only as a secondary remark that the
  oscillators and filter have their own character.

## Architecture

The reference unit is an analog-modeling synthesizer with two parts. Each part
is monophonic: two oscillators, one low-pass filter, one amp, and one effect.
The two parts have separate mono outputs. The headphone feed is mono. A pattern
stores both sounds plus a phrase for each part.

There is no general-purpose LFO. The review states that directly, and the
manual's synthesizer section has no control for one.

Memory on the hardware is 256 patterns and 16 songs. A pattern is one to four
pages. Each page is either 16 straight steps or 12 triplet steps, so a phrase
can be as long as 64 steps. Swing runs from 50 to 75 percent and delays the
even steps. Tempo runs from 20 to 300 BPM.

## Oscillators

Each part, as described in the manual:

- Oscillator 1 offers saw, square (the review's word is pulse), triangle, or
  the rear-panel audio input. The manual says oscillator 1 carries a stronger
  fundamental than oscillator 2, which is why it is the usual bass source.
- Oscillator 2 offers saw, square, and triangle. Its waveform selection is
  ignored in decimator mode.
- Balance crossfades the two oscillators. Modulated audio is produced on the
  oscillator 2 path, so the balance has to favour that side or the modulation
  stays quiet.
- Oscillator 2 pitch offset spans one octave down to four octaves up from
  oscillator 1. Oscillator 1 follows the keyboard or the phrase. The review's
  remark that oscillator 2 reaches further than oscillator 1 matches this offset.
- Modulation types are off, ring, sync, and decimator.
  - Off mixes the two oscillators. Small offsets thicken the sound. An octave
    offset is a common bass stack.
  - Ring modulation produces the sum and difference of the two pitches on the
    oscillator 2 output. Loudness depends on the relative phase.
  - Sync uses oscillator 1 to reset oscillator 2. The oscillator 1 waveform
    does not shape the synced result. Sweeping oscillator 2 pitch is the
    sync-lead gesture.
  - Decimator holds samples of oscillator 1 at a rate set by oscillator 2's
    pitch, and that stepped signal is the oscillator 2 output. A square on
    oscillator 1 has fewer changes for the hold to catch, so the effect is
    milder. The review's "downsampled" description matches a low hold rate.

Portamento is one knob, scaled 0 to 100. Turning it up lengthens the time the
pitch takes to arrive. It belongs to the part, not to individual steps.

The manual's modulation list stops at ring, sync, and decimator. Cross
modulation belongs to other instruments in the same maker's later virtual-analog
range, not to this one.

## Filter and envelope

One low-pass per part.

- Cutoff covers the audible range up to 20 kHz. With cutoff and envelope
  intensity both at zero, the part is effectively silent.
- Resonance runs from 0 to 100. Raising it emphasizes the cutoff region and,
  at extremes, can distort. The review says the filter will self-oscillate,
  that a sweep is not a smooth single peak, and that the tone sits closer to
  Japanese low-pass designs than to a thick American ladder.
- Envelope intensity runs from −100 to +100, with the centre at no effect. A
  positive setting starts brighter and falls back to the cutoff knob. A
  negative setting starts darker and falls back toward the knob, which is the
  only way to approximate an attack. There is no separate attack control.
- Decay runs from nothing to about 10 seconds.

The envelope restarts only after the previous gate has ended. A step whose
gate still overlaps the next note does not retrigger the filter. That rule
covers both the internal phrase and overlapping MIDI notes.

## Amp

The amp is a gate, a level, and a distortion switch. It is not an ADSR.

- Level runs from 0 to 100.
- Distortion is on or off. The review describes it as blunt, and notes that it
  pairs well with high resonance.
- With no amp envelope, a new trigger has a short click at the front. The
  review points that click out specifically.

The hardware ignores note velocity and the modulation wheel. Notes sent from
its own step keys go out at a fixed velocity of 100. It does receive pitch
bend. Bend range is up to an octave either way and is set in its MIDI mode.

## Effects

Each part has one insert effect, chosen by a type switch.

- Tempo delay. Depth raises the delayed level and the feedback together, and
  a high setting can distort. Time picks one of sixteen multiples of a step:
  1/4, 1/3, 1/2, 2/3, 3/4, 1, 1.33, 1.5, 2, 2.5, 3, 4, 5, 6, 7, 8. The review
  adds that the shortest setting behaves like a flanger, that the longest can
  pass a second at slow tempos, and that a fast tempo makes the longest
  settings unavailable. Delay follows the pattern tempo, or an external MIDI
  clock when the unit is slaved.
- Chorus/flanger. Depth moves the effect from a mild chorus toward a flanger
  and brings feedback in. Time is the LFO rate, given in the manual as
  0.2 Hz up to 5 kHz. The top of that range is audio-rate and harsh. It is
  not locked to tempo.

The effects are per part, not a shared master send, so the two parts can echo
against each other.

## Sequencer

Each step stores a trigger, a pitch, and a gate time. Gate time is measured in
steps, from a quarter of a step up to 64. A value of 1 is one step long. There
is no per-step velocity. Accent, on the companion rhythm machine, is not a
control here. Glide is the part portamento knob, not a step flag.

Motion sequence stores the movement of one knob per part, recorded while the
pattern plays, for up to 64 steps. Smooth playback connects the stored values.
Trig Hold applies the stored value when that part triggers a note. Recording a
second knob replaces the first. An original-value lamp lights when a knob
passes the value stored with the pattern.

Sixteen step keys show triggers, or pitches while the keyboard function is on.
Phrases longer than 16 steps are edited a page at a time. The scale is straight
16ths or 12-step triplets. Swing has no effect in triplet mode.

The two parts have independent MIDI channels. The factory assignment is
channel 1 and channel 2. Putting both parts on one channel stacks them under
an external controller.

## What ER-A1 takes from that research

- Two monophonic parts, each with two anti-aliased oscillators (polyBLEP saw
  and square, a mellow triangle), balance, and an oscillator 2 offset from
  −12 to +48 semitones. Oscillator 1 is given a little extra fundamental.
- Modulation modes off, ring (bipolar multiply), sync (oscillator 1 resets
  oscillator 2, and oscillator 1's wave does not shape the slave), and
  decimator (sample-and-hold of oscillator 1 at oscillator 2's rate, with a
  coarser bit depth as oscillator 2 drops).
- A nonlinear 4-pole low-pass. Resonance can scream, the feedback amount
  ripples with cutoff, and high resonance saturates. With envelope intensity
  at zero, a low cutoff is dark enough to silence the part. Positive intensity
  falls from bright to the knob. Negative intensity rises from dark toward the
  knob.
- The amp is a fast gate (about 0.4 ms open, 4.5 ms close) plus a short blip
  on a fresh trigger, then level, then an on/off distortion stage. Overlapping
  notes do not restart the filter envelope. A note that starts after the gate
  has closed does.
- Portamento slews toward each new pitch whenever the knob is up, including
  after a rest. The manual treats portamento as a glide between successive
  notes, not as a legato-only feature.
- Per-part tempo delay and chorus/flanger. Delay time locks to the host or
  internal tempo using the step multiples above, and the bottom of the knob
  shortens into a flanger-like range. Chorus rate runs from a slow sweep into
  audio rate. Depth on both effects adds feedback.
- Phrases up to 64 steps (four pages of 16), swing of 50–75 on even steps, and
  one motion lane per part in Smooth or Trig Hold. The sequencer follows host
  tempo and transport. Panel Play runs it while the host is stopped.
- Pitch bend, with a bend-range knob. Velocity is ignored unless the Velocity
  knob is raised.

The plugin pans the two parts slightly and sums them to stereo. The hardware
jacks were two independent mono outs. The stereo image is there so one rack
device is usable. Pan is a parameter, so both parts can be centred.

## Additions for playing from Reason

These controls are not on the reference instrument. They default to a state
that leaves the extra behaviour out of the way.

- Play mode defaults to MIDI. A new instance does not run the step sequencer.
  Incoming notes play the instrument. Sequencer and Both are optional.
- Layer routing is the default. Every incoming channel plays both parts, so
  one Reason note lane drives the stack. Split puts part 1 on channel 1 and
  part 2 on channel 2, matching the hardware's factory MIDI assignment.
- An optional mod section (type, destination, speed, depth, tempo sync). The
  hardware has no LFO, so this section defaults to Off. Tempo sync quantises
  its rate to beat divisions. On the hardware, the tempo-locked modulator is
  the delay, and the free-running modulator is the chorus LFO. Both of those
  are still here.
- Cross mod is a fifth oscillator-mod position: oscillator 2 phase-modulates
  oscillator 1, and that result is heard on the oscillator 2 side.
- Per-step accent and glide in the pattern editor. Accent raises level and
  opens the filter a little for that step. Glide forces at least a medium
  portamento time on that step. Hardware phrase data is only trigger, pitch,
  and gate.
- A velocity knob, default 0. Raise it if a Reason velocity lane should change
  level. At 0 the part ignores velocity, as the hardware does.
- MIDI drag-out of each part, or both, as a `.mid` file. Reason does not
  accept MIDI output from a VST instrument, so the pattern leaves as a file
  drop. The drag handle follows the same approach as Chordsmith.

## Known gaps

- No audio input, so oscillator 1 cannot be an external signal, and the plugin
  cannot be used as a filter for another source.
- No song mode, pattern set, or a 256-pattern internal bank. The host program
  list holds the factory sounds, and the project stores the edit.
- No triplet or 3/4 scale. Patterns are straight 16ths, 16 to 64 steps. Swing
  still works.
- No realtime recording from the step keys or from MIDI into the phrase. Steps
  are edited on the panel. Reason's lane is where notes are recorded.
- Motion is one target per part, stored once per step, not a freehand
  high-rate recording. Smooth playback interpolates those steps.
- The filter, oscillators, and effects follow the manual and the 1999 review.
  They are not a cycle-accurate replay of the TMS57070 program. A hardware
  unit will still differ in the exact resonance ripple, the converter grit,
  and the chorus at the top of its rate range.
- Per-step glide and accent do not fully round-trip through a dragged MIDI
  file. The file contains notes, timing, and a louder velocity on accented
  steps. Portamento on playback is the part's Portamento knob. With Velocity
  at 0, accent velocity in the file is ignored.
- NRPN, system-exclusive dumps, and the original program-change map are not
  implemented. Every knob is an ordinary host parameter, which is what a
  Reason automation lane attaches to.
- The original-value lamp compares the current knobs with the loaded factory
  program. It does not track an unsaved hardware write the way the unit's
  lamp did.
