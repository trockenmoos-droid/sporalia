SPORALIA v1.0.0
Granular instrument — trockenmoos audio plugins
www.trockenmoos.com/plugins


WHAT IT IS

A granular synthesizer that plays in tune. Load a sample, or use the
texture it generates for itself at startup, and play it from your
keyboard: 16 voices, a filter per voice, built-in space, 30 presets
across drums, bass, pads, keys, percussion, drones and FX.

Three controls you will not find on other granular plugins:

  GERMINATE  A grain can seed a descendant that carries on from where
             the parent is in the sample, a consonant step higher.
             Three generations deep, each shorter and quieter, so the
             cloud branches and thins out by itself.

  HARMONY    Snaps every grain's random transposition to the nearest
             consonant interval, so a three-octave pitch spread is a
             chord instead of mud.

  GLIDE      Each grain sweeps up to two octaves across its own
             lifetime. Short grains become chirps, long ones swells.

Right-click "load sample" to return to the generated texture.


INSTALLATION

Windows
  Copy Sporalia.vst3 to
      C:\Program Files\Common Files\VST3\
  Rescan plugins in your DAW. Sporalia appears under the vendor
  "trockenmoos", as an instrument.
  Without a DAW: run the program in the Standalone folder.

macOS
  Copy Sporalia.vst3     to  ~/Library/Audio/Plug-Ins/VST3/
  Copy Sporalia.component to ~/Library/Audio/Plug-Ins/Components/
  Logic and GarageBand load only the .component (Audio Unit); Ableton
  Live, Reaper, Bitwig, Cubase and most others use the .vst3.
  In Finder: Go -> Go to Folder...

  The plugin is not notarized by Apple, so macOS blocks it at first.
  Open Terminal and paste:
      xattr -cr ~/Library/Audio/Plug-Ins/VST3/Sporalia.vst3 \
                ~/Library/Audio/Plug-Ins/Components/Sporalia.component
  Or, without Terminal: when macOS shows the warning, open
  System Settings -> Privacy & Security, scroll down, click Open Anyway.

  In Logic: Settings -> Plug-in Manager, select Sporalia, then
  "Reset & Rescan Selection". Logic remembers a plugin that failed its
  check once and will not retry on its own.

Linux
  Copy Sporalia.vst3 to  ~/.vst3/
  Copy Sporalia.lv2  to  ~/.lv2/
  Rescan in your DAW (Bitwig, Reaper, Ardour). The standalone program
  runs directly.


FIRST STEPS

  1. Open it on a MIDI track and play. It makes sound immediately —
     no sample needed.
  2. Step through the presets with the arrows in the header, or click
     the name for a menu by category.
  3. Arm a tool in the right-hand column and drag in the display:
     vertical and horizontal drag steer two parameters at once.
  4. Turn HARMONY up, then PITCH VAR: a wide spread stays in tune.


REQUIREMENTS

  Windows 10/11 · macOS 10.13+ (Apple Silicon and Intel) · Linux x86_64
  VST3 and Standalone everywhere, AU on macOS, LV2 on Linux.


MADE WITH AI

The ideas, concepts and testing are mine. The code is written entirely
by Claude, an AI by Anthropic. I do not write code myself. The
development log in this package shows how it was built, including the
parts that did not work the first time.

Free, and it stays that way. Use it in your own music, commercially too.
Bug reports very welcome: chris@trockenmoos.com


- - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -


SPORALIA v1.0.0 — kurz auf Deutsch

Ein granularer Synthesizer, der in Stimmung spielt. Eigenes Sample
laden oder die Klangtextur nehmen, die sich das Plugin beim Start
selbst erzeugt. 16 Stimmen, Filter pro Stimme, Hall, 30 Presets.

Drei Regler, die es anderswo so nicht gibt:
  GERMINATE  Körner säen Nachkommen aus, eine konsonante Stufe höher.
  HARMONY    Rastet die Tonhöhenstreuung auf konsonante Intervalle.
  GLIDE      Jedes Korn durchläuft bis zu zwei Oktaven.

Installation: Windows nach C:\Program Files\Common Files\VST3\,
macOS nach ~/Library/Audio/Plug-Ins/VST3/ bzw. .../Components/,
Linux nach ~/.vst3/ bzw. ~/.lv2/. Unter macOS einmal freigeben
(siehe xattr-Zeile oben).

Gratis, und das bleibt so. Fehlerberichte gerne an
chris@trockenmoos.com
