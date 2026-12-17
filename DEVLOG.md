# SPORALIA — Entwicklungslog

**trockenmoos audio plugins** · granularer Synthesizer · VST3 / AU / LV2

Dieses Log hält fest, wie Sporalia entstanden ist: was gebaut wurde, was dabei
schiefging, und welche Messung jeweils die Entscheidung getroffen hat.

Der Code stammt vollständig aus der Zusammenarbeit mit Claude (Opus 5).
Christoph liefert Konzept, Gehör und Hardware-Test; der Code wird nicht von
Hand geschrieben. Das Log ist absichtlich auch dort ehrlich, wo etwas nicht
funktioniert hat — die Fehlschläge sind der interessantere Teil, und ohne sie
sähe die Zusammenarbeit glatter aus, als sie ist.

Stand: v1.0.0, veröffentlicht am 13. Dezember 2026, dem 3. Adventsonntag;
1.0.1 vorbereitet am 14. Dezember 2026 (Sample im Projekt, eigene Klänge).
Die jeweils laufende Version steht links unten in der Oberfläche.

---

## Ausgangspunkt

Ein einziges Bild: ein Mockup einer Plugin-Oberfläche. Dunkles Moosgrün,
Sporen auf einem Waldboden, eine Werkzeugspalte rechts, eine Reglerreihe
unten. Kein Code, keine Spezifikation, kein Klangbeispiel.

Alles Weitere musste aus dem Bild abgeleitet werden — auch die Frage, was die
Beschriftungen überhaupt bedeuten sollen.

---

## Stufe 1 — Engine und Oberfläche

JUCE-8-Projekt, granulare Engine, dunkle Oberfläche im Stil des Mockups.

Die Engine: ein Pool aus Körnern, ein Scheduler, der sie nach DENSITY aussät,
pro Korn eine eigene Transposition, Lesefenster und Panorama. SHAPE verzieht
das Kornfenster von perkussiv bis symmetrisch. Dazu POSITION, LENGTH,
SCATTER, FEEDBACK, STRETCH, MIX.

Die Oberfläche zeichnet ihre Regler selbst: dünne Ringe mit Sporenstreuung
statt gefüllter Flächen, weite Laufweite in der Schrift.

---

## Stufe 2 — Die Werkzeugspalte

Die acht Symbole rechts (GATHER, BLOOM, DRIFT, MELT, ERODE, GERMINATE,
DISSOLVE, SLEEP) sahen im Mockup wie Regler aus, ergaben als Regler aber
keinen Sinn — sie stehen bereits alle in der unteren Reihe.

Entscheidung: es sind **Gesten-Modi über der Anzeige**. Werkzeug scharfschalten,
im Sporenfeld ziehen — senkrecht steuert den Hauptparameter, waagrecht den
zweiten. Alles läuft über die Parameterverwaltung mit korrekten Host-Gesten,
also zeichnet die DAW die Automation auf und Rückgängig funktioniert.

DRIFT brauchte dafür einen neuen Engine-Parameter: ein langsamer Zufallsweg,
der den Lesepunkt um den Playhead wandern lässt — anders als SCATTER, das
jedes Korn einzeln verstreut.

MELT merkt sich beim Mausklick den Ausgangszustand und rechnet von dort aus.
Zieht man zurück, macht sich die Zufälligkeit wieder auf, statt neu zu
würfeln.

---

## Stufe 3 — Vom Drone zum Instrument

Das Plugin war als Synthesizer angemeldet, ignorierte MIDI aber vollständig:
es dröhnte, sobald ein Sample geladen war.

Umbau auf 16 Stimmen, jede mit eigenem Korn-Scheduler und eigener Hüllkurve.
Körner gehören einer Stimme und sterben mit ihr. MIDI-Ereignisse teilen den
Block, Notentiming ist also sample-genau statt auf die Puffergröße gerastert.

Zwei Details, die man erst beim Spielen merkt: Stimmenklau bevorzugt Stimmen,
die bereits ausklingen, und ein geklauter Platz zählt einen Generationszähler
hoch, damit verwaiste Körner der alten Note aufhören statt die Hüllkurve der
neuen zu benutzen. Ohne das hört man Geister, sobald man schneller als
16 Stimmen spielt.

Außerdem: nur noch Ausgang, kein Eingangsbus. Hosts listen das Plugin dann
unter Instrumenten.

---

## Stufe 4 — Eine Korrektur

Claude behauptete, es könne das Plugin nicht selbst bauen und müsse alles
über GitHub Actions laufen lassen. Christoph widersprach: in den anderen
Projekten der Serie wird sehr wohl lokal gebaut und getestet.

Er hatte recht. Die Sitzung läuft in einem Linux-Container mit Compiler —
JUCE holen, bauen, Tests laufen lassen geht direkt. Nur Windows- und
macOS-Binärdateien brauchen die CI, weil die ihre eigenen SDKs voraussetzen.

Danach entstand ein Offline-Test, der Audio ohne DAW rendert und misst. Er
fand sofort einen echten Fehler:

> **Ein Sechs-Noten-Akkord war exakt so laut wie eine einzelne Note.**
> Die Stimmen-Normalisierung teilte durch √N — genau das Wachstum, das
> unkorrelierte Stimmen beim Summieren haben. Beides hob sich auf.

Korrigiert auf N^0,25: ein Akkord ist jetzt hörbar größer als eine Note, aber
nicht sechsmal lauter.

Ein Bildschirmfoto der Oberfläche fand drei weitere Fehler, die keine
Zahlenprüfung bemerkt hätte: die Schriftgrößen wurden von der
Look-and-Feel-Klasse überschrieben (der Titel stand als „SPORA…" da), Werte
erschienen als rohe Fließkommazahlen („0.6784119 %"), und eine Schaltfläche
wurde aus der linken Spalte gedrückt.

---

## Stufe 5 — Drei Plattformen

CMake wählt die Formate je nach System: VST3 und Standalone überall, AU unter
macOS, LV2 unter Linux. macOS baut universal (ARM und Intel), Windows bindet
die Laufzeit statisch ein, damit Nutzer nichts nachinstallieren müssen.

GitHub Actions baut alle drei und hängt bei einem Versions-Tag die ZIPs ans
Release. Der `macos-14`-Runner wird nicht mehr unterstützt — dieselbe Hürde
wie bei der MOOS-Serie; auf `macos-latest` umgestellt.

---

## Stufe 6 — Klang ab Werk

Ein granulares Plugin, das bis zum ersten geladenen Sample stumm bleibt, ist
ein schlechter erster Eindruck. Also erzeugt Sporalia beim Start acht Sekunden
Ausgangsmaterial selbst — nichts aufgenommen, nichts zu lizenzieren, keine
zusätzliche Dateigröße. Deterministisch, damit ein Preset, das auf eine
Position zeigt, dort beim nächsten Mal dasselbe findet.

Die erste Fassung war eine Klanglandschaft: tiefes Bett, angeschlagene
Resonanzen, Tropfen, Luft. Alle Zahlenprüfungen liefen durch. **Das
Spektrogramm fand drei Fehler, die keine davon gesehen hätte:**

1. **Die Anschläge klangen sekundenlang nach.** Bei Abklingzeiten bis 3 s und
   Anschlägen alle 0,4 s überlagerten sich ein Dutzend und verschmolzen zu
   einem Dauerton, statt als Schläge lesbar zu sein.
2. **Das Rauschbett war breitbandig.** Ein einpoliger Tiefpass hat 6 dB pro
   Oktave und ließ Zischen über das ganze Spektrum durch — die Textur wurde
   zur Wand.
3. **Die Tropfen hielten ihren Zielton.** Der Tonhöhenverlauf war vor dem Ende
   der Hüllkurve fertig und ließ einen stehenden Ton übrig. Das klingt nach
   Synthesizer-Piep, nicht nach Wasser.

Danach wurde die Luftschicht überkorrigiert (68 % Hochtonanteil, reines
Zischen) und musste wieder zurückgenommen werden.

**Lehre:** Pegel- und Stabilitätsprüfungen laufen auf einer Rauschwand
genauso grün durch wie auf gutem Material. Nach jeder Änderung am Generator
gehört das Spektrogramm angesehen.

---

## Stufe 7 — Presets

30 Stück in sieben Kategorien: Drums, Bass, Pads, Keys, Percussion, Drones,
FX. Sie liegen auch als Host-Programme vor, die DAW listet die Bank also
selbst.

Weil die Textur deterministisch ist, sind die Presets **gegen bestimmte Zonen
komponiert**: tiefes Bett für Kicks und Bass, Anschläge für Keys, Tropfen für
Percussion, Luft für Pads.

Jedes Preset wird gerendert und vermessen — klingt es, bleibt es endlich,
leckt es vor dem Notenanschlag, klebt es am Limiter, klingelt ein Drum-Preset
noch eine Sekunde später. Dabei fiel ein echter Engine-Fehler auf:

> **Eine gehaltene Stimme, deren Hüllkurve auf null abgeklungen war, zählte
> weiter mit.** Ein perkussives Preset ohne Sustain blockierte also die
> Lautstärke-Normalisierung: jede spätere Note wurde von Noten gedämpft, die
> niemand mehr hören konnte. Gehaltene Akkorde und Haltepedal hätten still
> Pegel verloren.

Gefunden wurde er daran, dass wiederholte identische Drum-Schläge um 3,6 dB
schwankten.

Zwei **Messfehler auf Claudes Seite** gehören auch ins Log:

- Der erste Pegelvergleich meldete 28 dB Abstand und drei „zu leise" Pads.
  Tatsächlich wurden Noten nur 0,5 s gehalten, während „slow bloom" 1,4 s
  Anstiegszeit hat — die Pads wurden mitten im Einschwingen gemessen.
- Der Drums-Demo schien dreimal zu leise. Die Analyse summierte zwei absichtlich
  dekorrelierte Kanäle zu Mono, was sich teilweise auslöscht. Das Plugin war
  in Ordnung.

Seither wird Gleiches mit Gleichem verglichen: Klänge mit Haltepegel an ihrem
Sustain, abklingende an ihrer Spitze. Die Trennlinie ist der Sustain-Parameter
selbst, nicht die Kategorie — eine Glocke mit −18 dB Sustain *soll* eine
Sekunde später leise sein.

---

## Stufe 8 — Die Stimmung

Christoph hörte sich die Presets an: „klingen sehr weird". Und: er wolle
weniger Textur-Maschine, mehr echten granularen Synthesizer.

Die Messung war eindeutig und schlimmer als erwartet:

| gespielt | erwartet | gemessen | Abweichung |
|---|---|---|---|
| C3 | 130,8 Hz | 40,4 Hz | −2051 cent |
| G3 | 196,0 Hz | 40,4 Hz | −2740 cent |
| C4 | 261,6 Hz | 52,4 Hz | −2786 cent |

**Das Instrument spielte nicht in Stimmung — nicht einmal falsch, sondern
inkonsistent falsch.** Ein granularer Synthesizer erbt seine Tonhöhe vom
Quellmaterial, und die Quelle war eine Klanglandschaft auf 55 Hz mit
*inharmonischen* Glockenverhältnissen. Ein transponiertes Korn kann damit nie
auf der gedrückten Note landen.

Das ist der eigentliche Unterschied zwischen Textur-Maschine und Instrument,
und er liegt in der Quelle, nicht in der Oberfläche.

Vier Änderungen:

1. **Tonale Quelle.** Die Textur ist jetzt eine Obertonreihe über C3. ROOT NOTE
   benennt die Note, die sie untransponiert spielt.
2. **ALIGN — tonhöhensynchrone Kornsetzung.** Bei tonalem Material summieren
   sich Körner, die an beliebigen Stellen der Wellenform beginnen, mit
   zufälliger Phase: sie verstärken oder löschen sich, und eine gehaltene Note
   flattert. Rastet man den Lesepunkt auf ganze Perioden, bleiben sie
   phasentreu. Bei eigenen Samples wird die Periode per Autokorrelation
   geschätzt und das Rasten übersprungen, wenn das Sample zu unpitched ist.
3. **Konstante Überlappungssumme.** Der Ausgang wird durch die laufende
   Fenstersumme geteilt statt durch die erwartete Überlappung. Der Pegel folgt
   damit der Quelle statt dem Zufall, wie viele Körner gerade übereinander
   liegen. Wiederholte Schläge: 3,6 dB → 0,6 dB.
4. **Vernünftige Tonhöhenstreuung.** Der Standardwert war 23 Halbtöne — das
   verschmiert jede Note zur Wolke. Das ist eine Textur-Einstellung.

Dazu kamen die beiden Dinge, die jedem Synthesizer gehören und hier fehlten:
ein **Filter pro Stimme** (ein einziges Filter auf der Summe ließe alle Noten
dieselbe Hüllkurve teilen — genau das lässt eine granulare Patch wie *eine*
Textur klingen) und **Hall**. Granular ohne Raum klingt wie ein Sampler, über
den jemand schrubbt.

Noch ein Fund: Die Textur verbreiterte sich über ±3,5 cent Verstimmung
zwischen links und rechts. Zu Mono summiert wurde daraus eine Schwebung von
wenigen Hertz auf jeder gehaltenen Note. Breite kommt jetzt aus
Phasenversatz.

**Ergebnis: ±5 cent über die Tastatur, von 2051 cent Abweichung.**

Ehrlich bleibt: eine gehaltene Note schwankt weiterhin um etwa 6 dB. Ein Teil
davon ist musikalische Bewegung, ein Teil Schwebung aus der
Tonhöhenstreuung — das ist granularer Synthese eigen.

---

## Stufe 9 — Was es sonst nirgends gibt

Die üblichen granularen Instrumente teilen sich denselben Regelsatz. Diese
drei sind Sporalias eigene.

### GERMINATE — Körner vermehren sich

Ein Korn kann auf seinem Höhepunkt einen Nachkommen aussäen, der dort
weiterliest, wo das Elternkorn gerade ist, und eine konsonante Stufe höher
springt. Bis zu drei Generationen, jede kürzer und leiser — die Verzweigung
läuft von selbst aus. Die Wolke öffnet sich nach oben und dünnt sich selbst
aus, statt ein flacher Strom bei einer Dichte zu sein.

Ein Detail entschied darüber, ob das überhaupt funktioniert:

> In der ersten Fassung wurde GERMINATE **leiser** statt reicher. Die
> Nachkommen zählten in den Nenner der Überlappungs-Normalisierung, blähten
> die Fenstersumme auf und wurden dadurch wegge­mittelt. Ein Nachkomme auf
> anderer Tonhöhe ist aber eine zusätzliche Schicht, keine weitere Kopie
> desselben Materials — er gehört nicht in den Nenner.

### HARMONY — Streuung, die in Stimmung bleibt

PITCH VAR verteilt die Transposition jedes Korns. Ab ein, zwei Halbtönen ist
das kein Chorus mehr, sondern Matsch — genau der Grund, warum der alte
23-Halbton-Standard falsch klang. HARMONY rastet jede Zufallstransposition auf
das nächste konsonante Intervall: Oktaven, Quinten, Terzen, 5. und 7. Teilton.
Drei Oktaven Streuung sind dann ein Akkord statt Brei.

Nachgewiesen mit einem reinen Sinus als Quelle, wo jedes Korn genau einen
Teilton beiträgt und das Spektrum damit direkt die Verteilung der
Korntonhöhen zeigt: Energie innerhalb von 35 cent um ein konsonantes Intervall
steigt von rund 5 % auf rund 20 %.

### GLIDE — jedes Korn wird eine Geste

Ein Korn durchläuft bis zu zwei Oktaven über seine eigene Lebensdauer, als
exponentieller Verlauf pro Sample. Kurze Körner werden Chirps mit Richtung,
lange werden Schwellen.

### Und das Fadenkreuz

Christoph fragte, wofür das Fadenkreuz in der Mitte da sei. Antwort: für
nichts — es war aus dem Mockup übernommene Dekoration, fest in der Panelmitte.

Das ist schlechter als kein Indikator, weil ein Fadenkreuz eine Position
behauptet. Es folgt jetzt der Leseposition, der Ring zeigt die Kornlänge, und
die Färbung wechselt, wenn SLEEP den Playhead einfriert.

---

## Über das Testen

Sporalia hat eine Testdatei, die Audio ohne DAW rendert und misst: Stille ohne
Noten, Abklingen nach Notenende, Akkord gegen Einzelnote, Stabilität bei
Stimmenklau und bei zufällig verdrehten Reglern, jedes Preset einzeln, die
Tonhöhengenauigkeit, und ein Bildschirmfoto der Oberfläche. Sie schreibt
Hörproben und Bilder mit, damit man hinhören und hinsehen kann statt nur eine
Zeile „bestanden" zu lesen.

Zwei wiederkehrende Lehren:

**Zahlenprüfungen sehen nicht, was man hört.** Die drei Texturfehler, die drei
Oberflächenfehler und die wertlose Beschriftung sind alle durch jede Prüfung
gerutscht und erst im Spektrogramm oder Bildschirmfoto aufgefallen.

**Ein Test, der einzelne verrauschte Messungen vergleicht, ist kein Test.**
Beide neuen Feature-Prüfungen schlugen anfangs sporadisch fehl, weil sie zwei
Zufallsrenderings gegeneinanderstellten. Sie mitteln jetzt über mehrere
Durchläufe, und GERMINATE wird über den spektralen Schwerpunkt gemessen statt
über die Lautstärke — Nachkommen verschieben Energie nach oben, statt mehr
davon zu erzeugen. Derselbe Fehler steckte im Preset-Pegeltest: das
Messfenster war zu kurz, um etwas auszusagen.

---

## Stufe 10 — Release

Veröffentlicht als v1.0.0 am 3. Adventsonntag, 13. Dezember 2026.

Zum Schluss ließ sich die Versionsnummer nicht aus der Entwicklungssitzung
heraus als Git-Tag setzen: die Policy der Arbeitsumgebung erlaubt Schreibzugriff
auf Branches, aber nicht auf Tags. Der Commit ging durch, das Tag musste
Christoph selbst setzen. Eine kleine, aber ehrliche Erinnerung daran, dass diese
Zusammenarbeit Grenzen hat, die nichts mit Können zu tun haben.

Was in 1.0.0 drin ist:

- Granulare Engine mit 16 Stimmen, Filter pro Stimme, Hall
- Tonale Startklangquelle, in Stimmung über die ganze Tastatur
- ALIGN, GERMINATE, HARMONY, GLIDE
- Werkzeugspalte als Gesten über der Anzeige
- 30 Presets in sieben Kategorien
- VST3 und Standalone für Windows, macOS und Linux; AU unter macOS; LV2 unter Linux

## Stufe 11 — Das Sample gehört ins Projekt

Der erste Fehlerbericht nach dem Release kam aus dem eigenen Arbeiten:
Projekt speichern, am nächsten Tag öffnen — und Sporalia spielt wieder die
generierte Textur. Keine Meldung, kein Hinweis, nur ein anderer Klang als
gestern.

Die Ursache stand in zwölf Zeilen. `getStateInformation` schrieb die
Parameter und die Preset-Nummer, mehr nicht; das geladene Sample war nie Teil
des Zustands. Beim Öffnen stellte der Host jeden Regler getreu wieder her —
POSITION auf 81 %, LENGTH auf 7,34 s — nur zeigten diese Werte nun in
Material, das der Benutzer nie ausgewählt hatte. Die unangenehmste Sorte
Fehler: es sieht alles richtig aus.

Zwei Wege standen zur Wahl. Nur den Dateipfad zu speichern wäre eine Zeile
gewesen und hätte denselben stillen Verlust gehabt, sobald die Datei
umbenannt oder verschoben wird oder das Projekt auf einen anderen Rechner
wandert. Also reist das Sample selbst mit: als FLAC komprimiert, 24 Bit,
Base64-kodiert in den XML-Zustand. Der Pfad kommt zusätzlich mit, aber nur
noch als Beschriftung — er sagt im Nachhinein, woher der Klang stammt, und
trägt keine Verantwortung mehr dafür, ihn wiederzufinden.

Drei Dinge, die sich erst beim Bauen zeigten:

**Das Audio darf nicht im Parameterbaum liegen bleiben.** Beim Laden wird der
Sample-Zweig aus dem Baum herausgenommen, bevor dieser an die APVTS geht.
Sonst trüge der Parameterzustand für den Rest der Sitzung ein paar Hundert
Kilobyte Audio mit sich herum — und schriebe beim nächsten Speichern eine
zweite, veraltete Kopie daneben. Beim Speichern wird derselbe Zweig vorher
entfernt und frisch angelegt.

**Komprimiert wird beim Laden, nicht beim Speichern.** Die FLAC-Kodierung
passiert einmal, wenn die Datei gelesen wird; das Speichern eines Projekts ist
danach nur noch ein Kopieren. Andernfalls hinge der Host bei jedem Sichern an
einer Kodierung, die niemand angefordert hat.

**Ein Zustand ohne Sample ist auch eine Aussage.** Er bedeutet: generierte
Textur. Eine Instanz, die gerade ein Benutzer-Sample hält, muss beim Laden
eines solchen Zustands dorthin zurückkehren, sonst bleibt beim Wechsel
zwischen Projekten der alte Klang hängen.

Was es kostet: 774 kB Zustand für drei Sekunden Stereo, 1,4 kB für die
generierte Textur. Die größte Abweichung beim Hin und Zurück beträgt
1,19e-07 — genau ein Bit von vierundzwanzig. Gegenüber Dateien bis 24 Bit ist
das verlustfrei; eine Float-Datei, die über Vollaussteuerung hinausgeht, wird
beim Einbetten auf 0 dBFS begrenzt.

### Was ein zweiter Blick noch fand

Der fertige Entwurf ging vor dem Commit durch eine unabhängige Durchsicht —
eine zweite Instanz, die den Code nicht geschrieben hatte und nicht wusste,
was er beweisen sollte. Vier Dinge kamen zurück, die beim Schreiben
untergegangen waren, und alle hatten dieselbe Form: der Fehler war behoben,
aber nur auf dem glatten Weg.

**Der Pfad verschwand genau dann, wenn man ihn braucht.** Der Sample-Zweig
wurde nur geschrieben, wenn komprimierte Daten vorlagen. Schlug die
Kompression fehl — mehr als acht Kanäle, eine Abtastrate, die FLAC nicht
annimmt —, fehlte im Zustand auch der Name und der Pfad. Also genau der
stille Rückfall, gegen den die ganze Übung gerichtet war. Der Zweig wird jetzt
immer geschrieben, sobald ein Benutzer-Sample zur Instanz gehört; das Audio
ist darin optional.

**Ein beschädigtes Projekt wurde beim nächsten Speichern endgültig
beschädigt.** Ließ sich das Audio nicht lesen, fiel das Plugin auf die Textur
zurück — und warf dabei die unlesbaren Bytes weg. Das nächste Sichern durch
den Host schrieb dann einen Zustand ohne jede Spur des Samples. Aus einem
sichtbaren Schaden wurde so ein unsichtbarer. Die Nutzlast bleibt jetzt
erhalten, auch wenn sie nicht zu gebrauchen ist.

**Stille zählt als Erfolg.** FLAC meldet einen kaputten Rahmen nicht; der
Dekoder liefert Nullen und gibt „in Ordnung“ zurück. Ein beschädigter Zustand
wäre also als Benutzer-Sample zurückgekommen, nur eben stumm, unter dem
richtigen Dateinamen. Deshalb liegt jetzt eine Prüfsumme über den
komprimierten Bytes (FNV-1a; `juce::MD5` steckt in einem Modul, das dieses
Plugin nicht lädt, und kryptographisch muss hier nichts sein). Stimmt sie
nicht, heißt die Beschriftung „(not restored)“ statt zu schweigen.

**Die Sechzig-Sekunden-Grenze waren keine Sekunden.** Die Obergrenze stand als
Sample-Zahl im Code — bei 44,1 kHz sind das vier Minuten und zwanzig Sekunden,
also potenziell fünfzig Megabyte im Projekt. Jetzt wird in Sekunden gerechnet.

Dazu kam ein Hinweis auf die Nebenläufigkeit: Hosts dürfen Zustände aus einem
eigenen Thread sichern, während die Oberfläche zeichnet. Seit dieser Stufe
teilen sich beide Seiten mehr als eine Zahl, also liegt ein Schloss um die
Sample-Felder und eines um den Anzeigepuffer.

Und ein Einwand gegen den Test selbst, der am meisten wert war: Abschnitt 6f
verglich den Puffer, aus dem die Oberfläche zeichnet, nicht den, aus dem die
Engine liest. Man hätte die Zeile löschen können, die das Sample überhaupt an
die Engine übergibt — alle Prüfungen wären weiter grün gewesen, und genau
dieser Fehler war der gemeldete. Der Test liest jetzt die Quelle der Engine.

Die Oberfläche zeigt weiterhin den Dateinamen; der vollständige Pfad
erscheint beim Darüberfahren. Dafür brauchte der Editor erst ein
`TooltipWindow` — der Hinweistext am Lade-Knopf steht seit Stufe 1 im Code und
wurde nie angezeigt, weil niemand da war, der ihn hätte zeichnen können.

Neu im Test: Abschnitt 6f prüft den vollständigen Weg — speichern, in eine
frische Instanz laden, die Quelle der Engine Wert für Wert vergleichen,
erneut speichern (ohne zweite Kopie), und zuletzt einen Zustand ohne Sample
laden. Abschnitt 6g nimmt sich die Ränder vor: eine Mono-Datei mit 44,1 kHz
(Bit für Bit identisch zurück) und ein Zustand, dessen Base64-Text in der
Mitte mutwillig zerstört wurde — dort muss die Beschriftung den Verlust
melden, der Pfad überleben und das erneute Speichern ihn nicht vollenden.
Dazu ein Bildschirmfoto der Oberfläche direkt nach dem Wiederherstellen, weil
die Zahlen zwar stimmen können, während die Beschriftung lügt. Diese Lektion
stand schon einmal in diesem Log.

---

## Stufe 12 — Eigene Klänge

Was Stufe 11 nebenbei möglich gemacht hat: wenn der Zustand das Sample tragen
kann, kann es auch eine Preset-Datei. Vorher wäre ein eigenes Preset ein Satz
Zahlen gewesen, der in irgendein Material zeigt — dieselbe Lüge wie der Fehler
aus Stufe 11, nur eine Ebene höher.

Ein Preset ist deshalb exakt das, was auch im Projekt steht: jeder Parameter,
die Preset-Identität, das Sample. Eine Datei pro Klang, im Anwendungsordner
des Benutzers:

    Linux    ~/.config/trockenmoos/Sporalia/Presets
    macOS    ~/Library/Application Support/trockenmoos/Sporalia/Presets
    Windows  %APPDATA%\trockenmoos\Sporalia\Presets

Im Kopf, über dem Namen: „save this sound…", darunter die eigenen Klänge unter
„my sounds", darunter wie bisher die Werkskategorien. Die Pfeile < und >
laufen jetzt durch eine einzige Liste — erst die dreißig Werkspresets, dann
die eigenen. Wer gerade drei Klänge gespeichert hat, erwartet sie am Ende der
Liste und nicht in einem getrennten Universum.

Entscheidungen, die Erklärung verdienen:

**Die eigenen Klänge stehen nicht in der Programmliste des Hosts.** Diese
Liste darf unter einem Host nicht wachsen und schrumpfen; viele gehen damit
schlecht um. Die Werkspresets bleiben die Programme, die eigenen leben im
Browser des Plugins.

**Das Sternchen misst nur die Parameter.** Ein getauschtes Sample ist ein
neuer Klang, aber nicht das Preset, das sich verschoben hat. Verglichen wird
gegen die Werte, mit denen das Preset ankam — OUTPUT ausgenommen, der war nie
Teil des Klangs.

**Löschen löscht den Namen, nicht den Klang.** Was gerade spielt, spielt
weiter; nur die Ablage ist weg. Alles andere wäre eine Überraschung mit Ton.

**Geschrieben wird über eine temporäre Datei.** Ein Preset mit Sample ist groß
genug, dass ein Absturz mitten im Schreiben sonst ein halbes Preset
hinterlässt — und die Hälfte, die bleibt, ist die, die sich noch laden lässt.

Zwei Kleinigkeiten, die beim eigenen Durchgehen auffielen und keine Stunde
gekostet haben: der Anzeigename wird beim Speichern kurz aus der APVTS kopiert,
und diese Kopie holte sich das Schloss der Sample-Felder, während sie bereits
im Parameterbaum stand — die einzige Stelle, an der sich zwei Schlösser
verschachtelt hätten. Und Windows hält bis heute ein paar Namen für seine
Geräte frei; ein Klang namens „con" hätte sich dort kommentarlos nicht
speichern lassen. Er heißt jetzt „con_".

Neu im Test: Abschnitt 6h speichert einen Klang mit Sample, lädt ihn in eine
frische Instanz, die auf der Textur steht, und vergleicht die Quelle der
Engine Wert für Wert (wieder ein Bit von 24 — die Kette aus Preset-Datei und
Projektzustand ist verlustfrei). Dazu: das Sternchen erscheint erst, wenn
wirklich ein Regler bewegt wurde; ein Klang auf der generierten Textur bleibt
1,4 kB groß und holt eine Instanz von einem Sample zurück; ein Name mit „../"
darin landet trotzdem im Preset-Ordner; ein wiedergeöffnetes Projekt nennt
weiterhin den Klang, mit dem es gespeichert wurde.

Vom geöffneten Browser gibt es kein Testbild. Ein PopupMenu wird ein echtes
Fenster, und der kahle X-Server, unter dem der Offline-Test läuft, beantwortet
das mit `BadAtom` und beendet den Prozess. Das ist kein Fehler im Plugin,
sondern die Grenze der Testumgebung — die Beurteilung des Menüs bleibt dort,
wo sie ohnehin hingehört: beim Öffnen des Plugins.

---

## Stufe 12 — Ein Regler für die Breite

Unter dem Video auf YouTube meldete sich ein Tonmeister: der Ausgang sei in
Wahrheit binaural, Teile des Signals lägen absichtlich gegenphasig, und auf
einem Telefon falle deshalb der Pegel ab, die Höhen verschwänden und es klinge
schachtelig. Ob der digitale Partner das nicht auf echtes Stereo umstellen
könne.

Die Vermutung lag nahe genug, um sie zu messen statt sie zu beantworten.

**Es löscht nichts aus.** Über alle Demos und Presets: Korrelation zwischen
links und rechts null, Pegelverlust beim Summieren exakt 3,0 dB. Das ist der
Wert, den zwei unkorrelierte Kanäle rechnerisch verlieren — bei echter
Gegenphase läge er weit darunter und die Korrelation im Minus.

**Und es fehlen keine Höhen.** Der Test dafür ist |L+R| geteilt durch |L|+|R|,
Band für Band: 1,0 wäre perfekt in Phase, 0,71 der Zufallswert, 0 die
Auslöschung. Von 20 Hz bis 20 kHz liegt alles zwischen 0,69 und 0,98, kein
Band darunter. Der Verlust ist flach über die Frequenz — kein Kammfilter, kein
Loch. Die Bässe stehen besser als der Zufallswert, bei den Drum-Presets nahe
0,98, also fast mono: der Sub-Layer der Textur ist ausdrücklich mittig, und
das zahlt sich hier aus.

Im Code steckt auch nichts Binaurales. Die Körner werden mit Kosinus und Sinus
gepannt, beide Faktoren positiv; die Breite kommt daher, dass jeder Oberton
der Quelle in beiden Kanälen eine andere Anfangsphase hat. Keine HRTF, kein
Haas, kein invertierter Kanal.

Die Diagnose war also falsch. Der Wunsch dahinter nicht: drei Dezibel sind
drei Dezibel, und auf einem Telefon ist die Breite ohnehin verloren. Wer dafür
mischt, soll wählen können.

**WIDTH** ist eine Mitte/Seite-Matrix vor dem Limiter — vor und nicht nach ihm,
damit der Limiter sieht, was das Plugin tatsächlich verlässt. Die Mitte bleibt
unangetastet, skaliert wird nur die Seite. Dadurch ist 100 ein echter Bypass
und 0 eine echte Monosumme, ohne dass der Regler nebenbei die Lautstärke
verändert, wie es eine Entzerrung nach Leistung täte. Geglättet über 20 ms,
weil ein Sprung im Seitenanteil auf gehaltenem Material als Knacken hörbar
ist. Und wie OUTPUT wird WIDTH von keinem Werkspreset angefasst: das ist keine
Eigenschaft des Klangs, sondern der Abhörsituation.

Neu im Test: Abschnitt 6i prüft, dass bei 0 beide Kanäle Wert für Wert
identisch sind, dass dort beim Summieren nichts verlorengeht, und dass 100 die
Breite unverändert lässt.

Zwei Fehlschläge gab es dabei, beide meine. Der erste: Ich hatte den Parameter
nach `prepareToPlay` gesetzt, also lief die Glättung noch, und der Vergleich
beider Kanäle fiel in die Rampe. Dieselbe Sorte Fehler wie damals, als ich
Presets mit 1,4 Sekunden Anstieg eine halbe Sekunde lang gemessen habe. Der
zweite: Ich wollte den Bypass belegen, indem ich zwei Instanzen Wert für Wert
vergleiche — die planen aber jede ihre eigenen Körner, und die Abweichung
betrug prompt ein Drittel der Vollaussteuerung. Dass 100 nichts tut, folgt
ohnehin aus der Rechnung selbst: mit Faktor 1 ergeben Mitte plus Seite und
Mitte minus Seite wieder genau links und rechts, und der Code überspringt die
Schleife an dieser Stelle. Geprüft wird jetzt das Messbare — dass das Stereobild
so breit bleibt wie bei einer unberührten Instanz, mit einem Dezibel Spielraum
für die Würfel.

---

## Werkzeuge

C++ mit JUCE 8. Gebaut und getestet unter Linux, Windows- und macOS-Binaries
über GitHub Actions. Analyse mit NumPy und Matplotlib. Der gesamte Code
entstand im Dialog mit Claude (Opus 5); dieses Log ebenfalls.
