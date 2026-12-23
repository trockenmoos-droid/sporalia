# Sporalia — granular instrument (VST3 / AU / Standalone)

A JUCE implementation of the Sporalia mockup: a sample-fed granular engine with
an animated spore-field display.

Development log: [DEVLOG.md](DEVLOG.md) — how it was built, what went wrong,
and which measurement decided each step. Intended for PDF export as a release
attachment, so it is written to be read on its own.

## Build

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --parallel
```

JUCE 8.0.4 is fetched automatically. Builds land in
`build/Sporalia_artefacts/Release/` and, with `COPY_PLUGIN_AFTER_BUILD`, are
installed to the system plugin folder. Pass `-DCOPY_PLUGIN_AFTER_BUILD=OFF` to
skip that.

**Formats are chosen per platform** in `CMakeLists.txt`: VST3 and Standalone
everywhere, plus AU on macOS and LV2 on Linux.

| Platform | Needs | Notes |
|---|---|---|
| Windows | Visual Studio 2022 | `cmake -B build -G "Visual Studio 17 2022" -A x64`. Static MSVC runtime, so no redistributable needed on the target machine. |
| macOS | Xcode 14+ | Builds a universal binary (arm64 + x86_64), deployment target 10.13. Unsigned builds need a right-click → Open, or `xattr -dr com.apple.quarantine` on the .vst3. |
| Linux | gcc 11+, ALSA/JACK and X11 dev packages | `sudo apt install libasound2-dev libjack-jackd2-dev libfreetype6-dev libfontconfig1-dev libx11-dev libxcomposite-dev libxcursor-dev libxext-dev libxinerama-dev libxrandr-dev libxrender-dev libglu1-mesa-dev mesa-common-dev` |

Cross-compiling plugins is more trouble than it is worth — each platform needs
its own SDK and signing. `.github/workflows/build.yml` builds all three on
GitHub's runners and uploads them as artifacts; pushing a `v*` tag attaches
zips to a release. That gets you Windows, macOS and Linux builds from one push,
which is the practical route to a cross-platform download page.

## Why it plays in tune (and did not before)

A granular synth inherits its pitch from its source. Sporalia's first texture
was a field-recording-style soundscape built on 55 Hz with *inharmonic* bell
ratios, so transposing a grain never landed on the note that was pressed.
Measured, it was **20 to 31 semitones out, and inconsistent**: playing C3, G3
and C4 returned 40, 40 and 52 Hz — the texture's own bed, not the note. That
is what made every preset sound wrong, and it is the difference between a
texture machine and an instrument.

Four changes fixed it:

1. **A tonal source.** The texture is now a harmonic series on C3 (130.81 Hz),
   so transposition produces real intervals. ROOT NOTE defaults to C3 — the
   note that plays it untransposed — and every preset uses it.
2. **Pitch-synchronous grain alignment (ALIGN).** With a tonal source, grains
   starting at arbitrary points of the waveform sum at random phase, so
   overlapping grains reinforce or cancel and a held note warbles. Snapping
   the read position to whole periods of the source keeps them coherent. At 0
   the grains run free, which is what a wash or an unpitched sample wants.
   For a loaded file the period is estimated by autocorrelation, and
   alignment is skipped when the sample is not pitched enough to mean
   anything.
3. **Constant-overlap-add.** Output is divided by the running window sum
   instead of by the expected overlap, so level follows the source rather
   than the accident of how many grains happen to be sounding. Repeated
   frozen drum hits went from 3.6 dB of variation to 0.6 dB.
4. **Sane pitch variance.** The old default was 23 semitones, which smears
   any note into a cloud. That is a texture setting; most presets now sit
   under 1 semitone and only FX go high.

Result: within about 5 cents across the keyboard, down from 2051.

## Three things other granular plugins do not do

Most granular instruments share the same control set: size, density, position,
spray, pitch, freeze. These three are Sporalia's own.

### GERMINATE — grains reproduce

At its peak, a grain can seed a descendant that picks up from where the parent
is in the source and steps to a consonant interval above it. Descendants can
seed their own, to three generations, each shorter and quieter than the last,
so the branching dies out on its own.

The result is a cloud that opens upward and thins out by itself instead of
being a flat stream at one density. Measured, it lifts the spectral centroid
from about 1380 Hz to 1950 Hz without adding level.

One engine detail made this work: propagated grains are excluded from the
overlap-add denominator. Counted there, they inflate the window sum and get
averaged away — GERMINATE actually made the sound *quieter* in the first
version. A descendant at another pitch is a layer on top, not a redundant
copy of the same material.

### HARMONY — pitch spread that stays in tune

PITCH VAR scatters each grain's transposition. Past a semitone or two that
stops being a chorus and becomes mud, which is exactly why the old
23-semitone default sounded wrong. HARMONY snaps each grain's random
transposition to the nearest consonant interval — octaves, fifths, thirds and
the 5th and 7th partials — so a three-octave spread is a chord rather than a
blur, and PITCH VAR becomes usable across its whole range.

Verified with a pure sine source, where each grain contributes exactly one
partial and the spectrum is a direct histogram of grain pitches: energy
landing within 35 cents of a consonant interval rises from about 5 % to about
20 %.

### GLIDE — each grain is a gesture

A grain travels up to two octaves across its own lifetime, as an exponential
sweep applied per sample. Short grains become chirps and clicks with
direction; long ones become slow swells. It is what gave the old texture's
water drips their character, available as a synthesis control.

## What makes it an instrument rather than a grain cloud

- **A per-voice filter.** Cutoff, resonance, envelope amount and key tracking,
  with its own state-variable filter per voice — so each note gets its own
  sweep. One filter on the summed output would make the whole instrument
  share a single envelope, which is exactly what makes a granular patch
  sound like one texture rather than several notes.
- **Space.** A built-in reverb. Granular with no room around it sounds like a
  sampler being scrubbed; a little reverb is what makes grains read as one
  sound rather than a stream of fragments.

## The startup texture

Sporalia generates its own source material at construction, so it makes sound
the moment it opens instead of sitting silent until you find a WAV. Nothing is
recorded or embedded — `Source/DefaultTexture.cpp` synthesises eight seconds
from scratch, so there is nothing to license and it costs no binary size.

Four layers over one fundamental, weighted along the length so POSITION
changes **timbre while the pitch holds** — which is what a granular instrument
wants from a position control:

| Layer | What it is | Why |
|---|---|---|
| Harmonic core | 18 harmonics of C3, each breathing on its own slow cycle | the reason it plays in tune |
| Sub | one octave below, centred | body when grains are transposed down into bass |
| Air | band-limited breath noise, partly correlated between channels | bow-and-breath character without hiss |
| Tuned transients | damped strikes on harmonics of the fundamental | the struck, damp character — reinforcing the pitch instead of fighting it |

Width comes from phase offsets, not detuning. Detuned channels beat against
each other, and summed to mono that beating becomes a few-Hz wobble on every
held note.

Measured across the texture, the spectral centroid moves from about 800 Hz to
2200 Hz as POSITION sweeps, so the control does real work. It is deterministic
(fixed seed), which matters because a preset that points at a position must
find the same material there next session.

Right-click **load sample** to return to it after loading a file.

The crosshair in the display tracks the read position, and the ring around it
is the grain length — it turns gold when SLEEP freezes the playhead. It used
to sit in the middle of the panel showing nothing, which is worse than no
indicator: a crosshair implies a position, so it should name the one that
decides what you hear.

### What the spectrogram caught

Three problems passed every numeric test and were only visible by looking:

- **Modal strikes rang for seconds.** With decays up to 3 s and strikes every
  ~0.4 s, a dozen overlapped at any moment and merged into a drone instead of
  reading as struck events. Decays are now 0.3–0.85 s.
- **The noise bed was broadband.** A single-pole lowpass is 6 dB/oct and leaked
  hiss across the whole spectrum, washing the texture into a wall. Now three
  cascaded poles.
- **The drips held at their top note.** The pitch sweep finished early and left
  a sustained tone on the tail, which reads as a synth blip rather than water.
  The sweep is now asymptotic, so it never has a hard corner.

Worth rendering `texture.wav` and looking at it after any change to the
generator — the level and stability checks will happily pass on a wall of hiss.

## Presets

Thirty factory presets in seven categories: Drums, Bass, Pads, Keys,
Percussion, Drones and FX. Browse with the arrows in the header, or click the
name for a menu grouped by category. They are also exposed as host programs,
so Ableton and friends show the bank in their own preset list.

Because the startup texture is deterministic, presets are **composed against
specific zones of it**:

| Position | What is there | Used by |
|---|---|---|
| 0.00–0.20 | low bed, dense and dark | kicks, bass |
| 0.20–0.45 | modal strikes, pitched | keys, wood, bells |
| 0.45–0.70 | drips and midrange air | percussion, FX |
| 0.70–1.00 | shimmer and high air | pads, shine |

They still work on your own sample — position is normalised — they just stop
being composed for what is underneath.

Two details worth knowing:

- **Drum presets freeze the playhead.** With SLEEP on and a short region, every
  hit reads from the same spot, so a kick is the same kick twice. Loading a
  preset parks the playhead at its stored position to make that reproducible.
- **OUTPUT is never changed by a preset.** It is your level trim, not part of
  the sound; resetting it on every preset change would be hostile.

Turning any knob marks the name with `*`, so the header never claims a preset
for a sound you have since edited.

### Level matching

The audit renders every preset and compares levels, but it compares like with
like: a sound with a sustain pedestal is judged at its sustain level, and one
that decays is judged on its peak, because a bell with −18 dB sustain *should*
be quiet a second later — its loudness lives in the attack. Splitting on the
sustain parameter rather than on category keeps that honest. The bank sits
within about 9 dB (sustaining) and 6 dB (decaying).

### A real bug the audit found

Repeating the same frozen drum hit gave peaks varying by 3.6 dB, which a drum
preset must not do. Part was randomness (scatter, jitter and pitch variance
are now near zero on the drum presets), but part was an engine defect:

A voice whose envelope has decayed to nothing — a percussive patch with no
sustain, still held — stayed allocated and still counted toward the voice
scaling, so every later note was attenuated by notes that could no longer be
heard. Held chords and sustain-pedal use would have quietly lost level. Such
voices are now skipped for both scaling and grain spawning.

Getting the level measurement wrong the first time reported a 28 dB spread and
three "too quiet" pads, which were really just being measured mid-attack:
the test held notes for 0.5 s while "slow bloom" takes 1.4 s to open.

## Playing it

Sporalia is an instrument: output bus only, no audio input, and it registers
as a synth rather than an effect. Load a sample, then play.

- **Polyphonic**, 16 voices. Each held note runs its own grain scheduler and
  its own ADSR, so grains belong to a voice and die with it.
- **ROOT NOTE** (default C3 / MIDI 60) is the note that plays at PITCH with no
  offset. Other notes transpose the grains from there.
- **ATTACK / DECAY / SUSTAIN / RELEASE** shape each voice. These are separate
  from SHAPE, which is the window on each individual grain.
- Velocity scales grain amplitude.
- Voice stealing prefers voices already in release; a stolen slot bumps a
  generation counter so orphaned grains from the old note stop rather than
  reading the new note's envelope.
- **MIDI GATE** off returns it to the original free-running drone, which is
  what you want on a pad track with no MIDI written.

Output level is normalised by expected grain overlap *and* by the live voice
count, so a ten-note chord doesn't arrive ten times louder than one note.

## Signal flow

Load a WAV/AIFF/FLAC via **load sample**. A playhead sweeps the region defined by
POSITION and LENGTH at the rate set by STRETCH (frozen by SLEEP). A scheduler
spawns grains at a rate derived from DENSITY, with timing irregularity from
JITTER. Each grain:

- reads from `playhead ± SCATTER × grain length`
- is transposed by `PITCH ± random(PITCH VAR)`
- runs backwards if DIRECTION is reversed
- is windowed by a raised cosine skewed by SHAPE (0 = percussive, 1 = symmetric)
- is panned by an equal-power law widened by SCATTER

The summed grains feed a short regeneration line controlled by FEEDBACK, then a
dry/wet crossfade (MIX), output trim, and a JUCE limiter at −0.5 dB.

Grain sums are normalised by expected overlap (`density × size`) so high-density
patches don't clip.

## What matches the mockup and what doesn't

Implemented: the full parameter set, the engine, the animated spore field, the
waveform strip with playhead, and the visual language (dark moss palette, ring
knobs with spore scatter, wide letter-spacing).

## The tool column

The eight glyphs on the right are **gesture modes over the display**, not extra
knobs. Arm one, then drag in the spore field: vertical drag steers the primary
parameter, horizontal drag the secondary. 300 px of travel covers a full range.
Values are written through the APVTS with proper begin/endChangeGesture, so the
host records automation and undo works normally.

| Tool | Vertical drag | Horizontal drag | Extra |
|---|---|---|---|
| GATHER | density | scatter (inverted) | particles are pulled toward the cursor |
| BLOOM | size | shape | grains spawn from the cursor |
| DRIFT | drift | stretch | — |
| MELT | randomise by drag distance | — | each parameter gets a fixed direction per gesture, weighted so pitch moves less than density |
| ERODE | jitter | scatter | — |
| GERMINATE | pitch | pitch var | — |
| DISSOLVE | feedback | mix | grains spawn from the cursor |
| SLEEP | — | — | latching toggle on the `freeze` parameter |

DRIFT needed a new engine parameter: a smoothed random walk (retargeting every
250 ms) that wanders the grain spawn point around the playhead, scaled by the
region length. It differs from SCATTER in that it moves the whole cloud slowly
rather than spraying each grain independently.

MELT snapshots its targets on mouse-down and interpolates from there, so
dragging back toward the origin unwinds the randomisation rather than
re-scrambling — you can dial in how far gone you want the patch to be.

Not implemented — these are the natural next pieces of work:

- **Per-knob thumbnail visualisers** — currently generic rings rather than the
  bespoke illustrations in the mock.
- **The drawable grain-envelope curve** and the GRAIN / ENV / LFO / SEQ tab row.
  ADSR now exists as four knobs; the mockup's editable breakpoint curve would
  replace SHAPE's fixed window with arbitrary points.
- **A/B compare, undo/redo, preset browser.**
- **MICRO macro morph pad** (bottom-left hexagon).
- **Modulation matrix** — LFOs and the sequencer have no engine hooks yet.

Two things worth flagging before you go further: the engine is currently
single-threaded per block with a 256-grain pool, which is fine up to ~120
grains/sec but will need a lock-free free-list if you push density much harder.
And `setSource` suspends processing, so sample swapping is click-free but not
glitch-free under a running transport — a double-buffered atomic pointer swap is
the usual fix.

## Licence

SPORALIA is free software: you can redistribute it and/or modify it under the terms of the **GNU Affero General Public License, version 3**, as published by the Free Software Foundation. See [LICENSE](LICENSE) for the full text.

The plugin is built with [JUCE](https://juce.com), used here under the AGPLv3 arm of its dual licence, together with the Steinberg VST3 SDK that ships with JUCE. Choosing AGPLv3 is what keeps those licences compatible, and it is why the complete source is published here.

It comes with no warranty.
