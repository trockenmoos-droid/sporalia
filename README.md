# Sporalia — granular instrument (VST3 / AU / Standalone)

A JUCE implementation of the Sporalia mockup: a sample-fed granular engine with
an animated spore-field display.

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

## The startup texture

Sporalia generates its own source material at construction, so it makes sound
the moment it opens instead of sitting silent until you find a WAV. Nothing is
recorded or embedded — `Source/DefaultTexture.cpp` synthesises eight seconds
from scratch, so there is nothing to license and it costs no binary size.

Four layers, weighted differently along the length so POSITION finds different
character rather than the same wall everywhere:

| Layer | What it is | Why |
|---|---|---|
| Ground bed | detuned low partials, beating, under cascaded-lowpass noise | foundation; grains always find something |
| Modal strikes | damped sines at inharmonic ratios, struck irregularly | pitched material worth transposing — what GERMINATE plays with |
| Drips | short blips sweeping upward in pitch | the wet part; a real drop rises as the cavity closes |
| Air | high broadband hiss, slowly breathing, plus three drifting tones | gives small grain sizes something up top to find |

Measured across the texture, the spectral centroid moves from about 800 Hz to
2200 Hz as POSITION sweeps, so the control does real work. It is deterministic
(fixed seed), which matters because a preset that points at a position must
find the same material there next session.

Right-click **load sample** to return to it after loading a file.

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
