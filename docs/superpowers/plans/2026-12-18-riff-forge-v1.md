# riff-forge Version 1 Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Eine native Windows-App, die spielbare Gitarrenriffs (6–8 Saiten) für Thrash, Brutal Death/Slam und Djent/Prog regelbasiert, erklärbar und per Seed reproduzierbar erzeugt, abspielt und exportiert.

**Architecture:** Zwei Schichten. `riffcore` ist eine reine C++20-Bibliothek ohne JUCE: Datenmodell, deterministischer Generator (Form -> Riff-Typ -> Rhythmus -> Tonhöhe -> Griffbrett -> Technik -> Drum-Guide), Messwerte, Presets, Text-Exporte. `riffapp` ist die JUCE-Schicht: Oberfläche, Klangerzeugung, Sequencer, MIDI-Datei, Dateien. Jeder Zustand ist ein „Rezept“ (Startanfrage plus Folge benannter Schritte), das beim Abspielen immer dasselbe Riff ergibt.

**Tech Stack:** C++20, MSVC (Visual Studio 2022), CMake 4.4 (Minimum 4.2 wie in strata), JUCE 9.0.7, Catch2 v3.16.1, nlohmann/json v3.12.0, alle per FetchContent mit festen Versionen (dieselben Versionen, die in `C:\STRATA\cmake\Dependencies.cmake` lokal funktionieren).

**Spec:** `docs/superpowers/specs/2026-12-18-riff-forge-design.md` (verbindlich). Research mit Quellen: `docs/research/2026-12-18-riff-generator-research.md`. Ausführende lesen beide vor der ersten Aufgabe.

## Phasendateien

| Phase | Datei | Branch |
|---|---|---|
| 0 Gerüst | `2026-12-18-riff-forge-v1-phase-0-scaffold.md` | `phase-0-scaffold` |
| 1 Kern-Grundlagen | `2026-12-18-riff-forge-v1-phase-1-core-foundation.md` | `phase-1-core-foundation` |
| 2 Rhythmus | `2026-12-18-riff-forge-v1-phase-2-rhythm.md` | `phase-2-rhythm` |
| 3 Tonhöhe und Griffbrett | `2026-12-18-riff-forge-v1-phase-3-pitch-fretboard.md` | `phase-3-pitch-fretboard` |
| 4 Pipeline, Kopplung, Genres | `2026-12-18-riff-forge-v1-phase-4-pipeline-genres.md` | `phase-4-pipeline-genres` |
| 5 Export | `2026-12-18-riff-forge-v1-phase-5-export.md` | `phase-5-export` |
| 6 Audio | `2026-12-18-riff-forge-v1-phase-6-audio.md` | `phase-6-audio` |
| 7 Oberfläche und Abnahme | `2026-12-18-riff-forge-v1-phase-7-ui.md` | `phase-7-ui` |

Die Phasen bauen in dieser Reihenfolge aufeinander auf. Aufgaben heißen `P<Phase>.<Nr>`.

## Global Constraints

- Plattform: Windows 11 x64, lokal, offline. Keine Netzwerkverbindung und keine Telemetrie in der App. (Netz nur beim ersten `cmake`-Konfigurieren für FetchContent.)
- `riffcore` enthält kein JUCE-Include. Abhängigkeiten von `riffcore`: Standardbibliothek und nlohmann/json.
- Determinismus: gleiche `Request`/gleiches `Recipe` und gleiches Preset ergeben ein byte-gleiches Ergebnis. Im Generator sind verboten: `std::random_device`, alle `std::*_distribution`, `rand()`, Uhrzeit, Zeigeradressen, Iteration über ungeordnete Container, Gleitkomma in Entscheidungen. Zufall nur über `riff::Rng` (PCG32). Gewichte und Kosten sind Ganzzahlen (Promille). Gleitkomma nur in Messwerten und Audio.
- Jede Regel, jeder Default und jeder Zielbereich trägt ein Quellenkürzel aus der Tabelle „Quellen“ oder eines der Kennzeichen `PRAXIS`, `PRAXIS-REF`, `DEF`. Ein Test erzwingt das für Preset-Dateien (P1.6). Im Code steht das Kürzel als Kommentar an der Regel und im `source`-Feld des Erklärungseintrags.
- Keine erfundenen Quellen, APIs oder Versionen. Wo dieser Plan „Prüfschritt“ schreibt, wird die genannte Stelle (JUCE-Header im Ordner `build/_deps/juce-src`, Paper, Spezifikation) gelesen, bevor Code entsteht. Weicht die Quelle vom Plan ab, gilt die Quelle; die Abweichung steht in der Commit-Nachricht.
- Kein Code aus `C:\STRATA` kopieren (AGPL). Nur Toolchain-Muster und Teststil. riff-forge-Quelltext ist MIT.
- Repo ist öffentlich: nur erfundene Testdaten, keine persönlichen Angaben, keine fremden Tabs oder Transkriptionen. Referenz-Riffs werden selbst komponiert. `privat/` bleibt in `.gitignore`.
- Sprache: Oberfläche und Dokumente Deutsch, Code-Bezeichner und Code-Kommentare Englisch. Quelltext UTF-8 (`/utf-8`).
- Tests zuerst (Catch2, Stil wie `C:\STRATA\tests\ParamsTests.cpp`: `TEST_CASE ("satz", "[tag]")`, `REQUIRE`). Keine Aufgabe gilt als fertig ohne grüne Tests und den Verifikationsschritt der Aufgabe.
- Keine eigenen Code-Review- oder Bug-Hunt-Aufgaben in diesem Plan. Bugs werden separat geprüft.
- Nichts installieren außer dem, was eine Aufgabe ausdrücklich nennt. MuseScore nur nach Zustimmung des Nutzers (P5.6).
- Spielbarkeit ist hart: `generate` liefert nie ein Riff mit Verletzung von Spannweite, höchstem Bund oder Anschlagsgeschwindigkeit. Reicht kein Material, entstehen längere Noten statt unspielbarer.
- `kEngineVersion` (Start: 1) wird erhöht, sobald eine Änderung die Ausgabe für ein bestehendes Rezept verändert. Golden-Dateien werden nur zusammen mit dieser Erhöhung erneuert.

## Review Focus

Fünf Eingabeklassen, die das Design nahelegt und die leicht untergehen. Jede hat ihren Test in der genannten Aufgabe.

1. Ungerade und wechselnde Takte (7/8, 5/4, Wechsel 4/4–7/8): Taktsummen stimmen, metrische Gewichte sind definiert, kein Ereignis überschreitet ohne Polymeter eine Taktgrenze. Tests in P2.1, P2.9, P4.1.
2. Extremes Tempo gegen Spielniveau (40 BPM, 300 BPM, Anfänger): Wenn keine Zelle unter die Anschlagsgrenze passt, entsteht ein gültiges Riff aus längeren Noten, keine Endlosschleife und kein leeres Riff. Tests in P2.4, P4.1.
3. Freie Stimmungen und Lagen außerhalb des Instruments (Grundton unter der tiefsten Saite, 8-Saiter in Drop-Stimmung, Ambitus über dem letzten Bund): Der Solver liefert immer einen Griff (Oktavfaltung mit Erklärungseintrag). Tests in P3.5, P4.1.
4. Beschädigte oder von Hand geänderte Preset- und Projektdateien (fehlende Quelle, unbekannter Schlüssel, alle Gewichte null, anderer Engine-Stand): klare Fehlermeldung mit JSON-Pfad, die App läuft mit dem letzten gültigen Stand weiter. Tests in P1.4, P1.6, P7.2.
5. Audiogerät fehlt oder wechselt Abtastrate und Puffergröße während der Wiedergabe: kein Absturz, Position bleibt taktgenau. Tests in P6.4, P6.5.

## Quellen

Kürzel für `source`-Felder. URLs wörtlich aus der Research. Diese Tabelle wird in P1.6 als `presets/sources.json` angelegt.

| Kürzel | Quelle | Trägt |
|---|---|---|
| S-GARZA2021 | Garza 2021, Music Theory Online, https://mtosmt.org/ojs/index.php/mto/article/view/648/144 | Time Feels, Riff-Typen, Bezug Riff–Feel, Kick/Snare-Verhältnis |
| S-LUCAS2018 | Lucas 2018, MTO 24.3, https://mtosmt.org/issues/mto.18.24.3/mto.18.24.3.lucas.html | Zyklen über 4/4-Hypermeter, getrennte Tonhöhen-/Rhythmuszyklen, Rotation, Naht |
| S-EASLEY2015 | Easley 2015, MTO 21.1, https://mtosmt.org/issues/mto.15.21.1/mto.15.21.1.easley.html | Riff-Schemata AAAB/ABB/AA'/Sequenz, Grundtonschritte, Modul ~4 Wiederholungen, Schluss durch Verlängerung, 160–190 BPM, D-Beat 3+3+2 |
| S-HUDSON2021 | Hudson 2021, https://www.mtosmt.org/ojs/index.php/mto/article/view/639/143 | Module 2/4/8, Breakdown als Formteil |
| S-TOUSSAINT2005 | Toussaint, https://archive.bridgesmathart.org/2005/bridges2005-47.html und https://ar5iv.labs.arxiv.org/html/0705.4085 | Euklidische Rhythmen E(k,n), Rotation |
| S-LHL | Longuet-Higgins & Lee nach Fitch & Rosenfeld 2007, https://web.uvic.ca/~aschloss/course_mat/MUS%20511/ARTICLES%20AND%20REFS%20FOR%20320/FitchRosenfeld20071.pdf | Metrische Gewichte, Synkopenmaß |
| S-WITEK2014 | Witek et al. 2014, https://pmc.ncbi.nlm.nih.gov/articles/PMC3989225/ | Mittlere Synkopierung = meister Groove |
| S-WNBD2005 | Gómez et al. 2005, https://archive.bridgesmathart.org/2005/bridges2005-73.html | WNBD |
| S-SIOROS2014 | Sioros & Guedes 2014, https://bpb-us-e1.wpmucdn.com/wp.nyu.edu/dist/4/23414/files/2022/01/SiorosGuedes2014.pdf | Synkopierung als Onset-Verschiebung, Entsynkopieren |
| S-HURON | Huron nach https://mutor-2.github.io/ScienceOfMusic/units/10 | Regression zur Mitte, Post-Skip-Reversal |
| S-TABSOLVER | Sayegh 1989; Burlet & Fujinaga; Bontempi 2024, https://www.arxiv.org/pdf/2407.09052 | Tab-Zuordnung als Kostenminimierung über einen Pfad |
| S-MUSPY | MusPy (Research Abschnitt 6, ohne URL) | pitch-class entropy, groove consistency |
| S-WIKI-THRASH | https://en.wikipedia.org/wiki/Thrash_metal | Chromatik, Tritonus, verminderte Intervalle, Palm-Mute, Downpicking |
| S-PG-THRASH | https://www.premierguitar.com/lessons/cram-session-thrash-metal-rhythms | Gallop, Reverse Gallop |
| S-WIKI-DEATH | https://en.wikipedia.org/wiki/Death_metal | Tremolo mit Palm-Mute, chromatische Folgen |
| S-WIKI-DEATHCORE | https://en.wikipedia.org/wiki/Deathcore | Breakdowns aus wiederholten gedämpften Leersaiten |
| S-PG-MORT | https://www.premierguitar.com/mort-deaths-apprentice-brutal-death-metal-riffs | Brutal Death: atonal, schnell |
| S-WIKI-SLAM | https://wikiwand.com/en/articles/Slam_metal | Slam = Mid-Tempo-Grooves |
| S-RIFFHARD | https://www.riffhard.com/?p=39044 (laut Research unverifiziert) | Blasts 180–240 BPM, Slams gefühlt 60–95 BPM |
| S-WIKI-DJENT | https://en.wikipedia.org/wiki/Djent | Palm-Mute, Synkopen, Polymeter, Extended Range |
| S-WIKI-FUNK | https://en.wikipedia.org/wiki/Funk | Call-and-Response (nur als Parameterherkunft) |
| S-LILJA | Lilja, https://uis.brage.unit.no/uis-xmlui/handle/11250/3047843 (laut Research nur Abstract gelesen) | Aeolisch/Phrygisch über Powerchords im klassischen Heavy Metal |

Kennzeichen ohne externe Quelle:

- `PRAXIS`: Praxis-Default. Ein vom Plan oder Ausführenden gesetzter, editierbarer Wert ohne Beleg in der Research.
- `PRAXIS-REF`: Praxis-Default, gemessen an den selbst komponierten Referenz-Riffs (P4.8).
- `DEF`: Definition ohne Ermessensspielraum (Intervalle einer Skala, General-MIDI-Schlagzeugnoten, Standardstimmung, PCG32-Konstanten).

Nicht in der Research, aber als Algorithmusnamen genutzt und vom Ausführenden an der Originalstelle nachzuschlagen: PCG32 (pcg-random.org, `pcg_basic.c`), Karplus & Strong 1983 und Jaffe & Smith 1983 (Computer Music Journal, gezupfte Saite), MusicXML 4.0 (W3C), Standard MIDI File 1.0. Alle Zahlenwerte dazu sind `PRAXIS` oder `DEF`.

## Ablauf des Generators

```
Request (Mode, Params, SeedSet) + Preset
  1 Form        planForm            Schema -> Slots (A, A', B ...)            Seed rhythm
  2 Riff-Typ    chooseRiffType      Gewichte je Feel (S-GARZA2021)            Seed rhythm
  3 Rhythmus    buildPhrase -> steer -> Operatoren -> unrollCycle             Seed rhythm
  4 Tonhöhe     generatePitchCell -> Operatoren -> assignPitches              Seed pitch
  5 Griffbrett  solveFretboard      Viterbi über Kosten (S-TABSOLVER)         kein Zufall
  6 Technik     applyArticulation -> decorateTechnique -> assignPicking      Seed pitch
  7 Drum-Guide  buildDrumGuide      festes Muster je Feel                     kein Zufall
  8 Messwerte   computeMetrics, analyzePlayability
Result (Riff, Metrics, PlayabilityReport)
```

Modi: `RhythmOnly` überspringt Stufe 4 (Ereignisse ohne Noten), `PitchOnly` ersetzt Stufe 3 durch ein gleichmäßiges Raster, `Coupled` läuft durch. Kopplung über Sperren: `regenerate` behält Rhythmus und erzeugt Töne neu (R->P) oder behält die Tonfolge je Takt und sucht unter 16 Kandidaten den Rhythmus, dessen metrische Gewichte am besten zu den Rollen der Töne passen (P->R), siehe P4.2.

Rezept: Der Zustand ist `Recipe` = Startanfrage plus Schritte (Neu-Erzeugen eines Teils, benannte Variation, Handbearbeitung). `replay` ergibt immer dasselbe Riff; Rückgängig entfernt den letzten Schritt (P4.3). Die Projektdatei speichert das Rezept und zur Kontrolle das Riff.

## Dateistruktur

```
CMakeLists.txt  CMakePresets.json  cmake/Dependencies.cmake
core/include/riffcore/   öffentliche Header (ein Thema je Datei)
core/src/                Implementierung, gleiche Dateinamen
presets/sources.json     Quellenregister
presets/genres/          thrash.json  slam.json  djent.json
tools/riffcli/Main.cpp   Konsolenprogramm ohne JUCE (Golden-Dateien, Exporte)
app/src/Main.cpp MainWindow.*
app/src/audio/           StringVoice GuitarSynth DrumSynth Sequencer PerformanceSlot AudioEngine
app/src/export/          MidiFileWriter
app/src/state/           Session ParamTable ExplainText Settings
app/src/ui/              Look TopBar ParamPanel TabLayout TabView InfoPanel Dialogs
tests/core/ tests/app/ tests/support/ tests/fixtures/ tests/golden/ tests/reference/
docs/ui/                 UI-Skizze und Bildschirmfotos
```

Header in `core/include/riffcore/` und die Aufgabe, die sie anlegt:

| Header | Inhalt | Aufgabe |
|---|---|---|
| `Version.h` | `kEngineVersion`, Versionsstring | P0.1 |
| `Rng.h` | PCG32, Teilströme | P1.1 |
| `Time.h` | `Tick`, `kPpq`, `TimeSig`, `Meter`, Dauer-Tokens | P1.2 |
| `Model.h` | `Note`, `Event`, `Riff`, `Instrument`, `Explanation` | P1.3 |
| `Params.h` | alle Parameter, `validate`, `sanitize` | P1.3 |
| `Json.h` | JSON für Modell, Parameter, Projekt | P1.4 |
| `RiffText.h` | Textformat für Riffs (Tests, Golden-Dateien) | P1.5 |
| `Preset.h` | `Preset`, Lader, Quellenprüfung | P1.6 |
| `MetricWeights.h` | LHL-Gewichte je Takt und Raster | P2.1 |
| `RhythmMetrics.h` | LHL, WNBD, IOI-Entropie, Groove-Konsistenz | P2.2 |
| `Euclid.h` | E(k,n) | P2.3 |
| `Pattern.h` | `Onset`, `PatternSpan` | P2.2 |
| `Cells.h` | Zellen (P1.6), `buildPhrase` (P2.4) | P1.6, P2.4 |
| `Steer.h` | Sioros-Verschiebung, Dichte- und Synkopensteuerung | P2.5 |
| `Ops.h` | benannte Operatoren Rhythmus und Tonhöhe | P2.6, P3.3 |
| `RiffTypes.h` | Riff-Typ-Wahl und -Regeln, Artikulation | P2.7 |
| `Polymeter.h` | Zyklus über Hypermeter | P2.8 |
| `Form.h` | Schemata, `RhythmLayer` | P2.9 |
| `Scales.h` | Skalen, Akkordformen | P3.1 |
| `PitchCell.h` | Intervallgang | P3.2 |
| `PitchAssign.h` | Rollen und Tonzuweisung | P3.4 |
| `Fretboard.h` | Griffbrett-Solver | P3.5 |
| `Playability.h` | Anschlagsmodell, Spielbarkeitsbericht | P3.6 |
| `Technique.h` | Slides, Legato, Bends, Pinch, Tapping, Dead Notes | P3.7 |
| `Metrics.h` | Zielbereiche (P1.6), `Metrics` (P3.8) | P1.6, P3.8 |
| `Generate.h` | `generate`, `regenerate` | P4.1, P4.2 |
| `Recipe.h` | Rezept, Variationsschritte, Bearbeitungen, `replay` | P4.3 |
| `Drums.h` | Drum-Guide | P4.4 |
| `Spelling.h` | Notenschreibweise (Bindungen, Punktierung, Triolen) | P5.1 |
| `Performance.h` | Zeitliste für Wiedergabe und MIDI | P5.2 |
| `AsciiTab.h`, `MusicXml.h` | Text-Exporte | P5.3, P5.4 |

## Abdeckung der Parameter aus Research Abschnitt 7

Jeder Parameter hat ein Feld in `riff::Params` (P1.3), eine Regel im Generator und ein Bedienelement (P7.5). Ein Test in P7.3 prüft, dass jedes Feld einen Eintrag in der Parametertabelle hat, ein Test in P7.5, dass jeder Eintrag ein Bedienelement hat.

| Research 7 | Feld | Wirkt in |
|---|---|---|
| Genre-Preset | `global.presetId` | P1.6 |
| Tempo | `global.bpm` | P3.6, P5.2 |
| Takt, Taktwechsel | `global.barSigs`, `global.grouping` | P1.2, P2.1 |
| Time Feel | `global.feel` | P2.7, P4.4 |
| Hypermeter | `global.riffBars` bei `rhythm.polymeter` | P2.8 |
| Riff-/Modullänge | `global.riffBars`, `global.repeats` | P2.9, P5.2 |
| Saitenzahl, Tuning | `global.instrument` | P1.3, P3.5 |
| Raster | `rhythm.grid` | P2.4 |
| Dichte | `rhythm.densityPermille` | P2.5 |
| Synkopenziel | `rhythm.syncopationTarget`, `syncopationTolerance` | P2.5 |
| Euklid k/n/Rotation | `rhythm.source`, `euclidK`, `euclidN`, `euclidRotation` | P2.3, P2.4 |
| Zellenlänge | `rhythm.cellLength`, `cellRepeatPermille` | P2.4 |
| Polymeter-Zyklus | `rhythm.polymeter`, `cycleSteps`, `cycleRotation` | P2.8 |
| Naht-Verhalten | `rhythm.seam` | P2.8 |
| Gallop-/Tremolo-Anteil | `rhythm.gallopPermille`, `tremoloPermille` | P2.4 |
| Pausen | `rhythm.restPermille` | P2.4 |
| Akzente | `rhythm.accentPermille` | P2.7 |
| Swing | `rhythm.swingPermille`, `swingUnit` | P5.2 |
| Humanisierung | `rhythm.humanizeTicks`, `humanizeVelocity` | P5.2 |
| Variationsstärke | `rhythm.variationStrength`, `rhythm.allowedOps` | P2.9 |
| Grundton | `pitch.rootMidi` | P3.4 |
| Skala/Modus/chromatisch | `pitch.scaleId`, `outOfScalePermille` | P3.1, P3.2 |
| erlaubte/verbotene Intervallklassen | `pitch.intervalWeights` (0 = verboten), `stepWeights` | P3.2 |
| Pedalanteil/-saite | `pitch.pedalPermille`, `pedalString`, `pedalOpen` | P3.4 |
| Akkordtyp | `pitch.chordId`, `chordOn` | P3.1, P3.4 |
| Ambitus/Lage | `pitch.ambitusLow`, `ambitusHigh`, `positionFret` | P3.2, P3.5 |
| Kontur | `pitch.contour`, `regressionPermille`, `postSkipReversalPermille`, `skipThreshold` | P3.2 |
| Motivoperatoren | `pitch.allowedOps`, `pitch.cellLength`, `holdTicks`, `pitchCycleLength`, `rootPlan`, `sequencePlan` | P3.3, P3.4 |
| Call-and-Response | `pitch.callResponse` | P3.4 |
| PM | `technique.palmMute` | P2.7 |
| Leersaiten | `technique.openStrings` | P3.5 |
| Slides, Bends, Pinch, HO/PO, Tapping | `technique.slidePermille`, `bendPermille`, `pinchPermille`, `legatoPermille`, `tapPermille`, `deadPermille` | P3.7 |
| Picking-Modell | `technique.picking` | P3.6 |
| Schema | `form.schema` | P2.9 |
| Wiederholungen 2/4/8 | `global.repeats` | P5.2 |
| Schlussbildung | `form.ending` | P2.9 |
| Breakdown-Generator | `form.breakdown` | P2.7 |
| Seed, Teil neu würfeln, Sperren | `SeedSet`, `RegenScope`, `Recipe` | P4.1–P4.3 |
| Modus 3: metrisches Gewicht steuert Tonwahl | `pitch.strongBeatStabilityPermille` | P3.4, P4.2 |
| Spielniveau (Design) | `playability.*` | P3.6 |

## Git-Ablauf (gilt für jede Phase)

1. Branch zu Phasenbeginn von `main` anlegen: `git switch main && git pull && git switch -c <branch>`. Ist die vorige Phase noch nicht abgenommen und gemergt, vom Branch der vorigen Phase abzweigen und das im Phasenbericht nennen.
2. Nach jeder Aufgabe: Tests grün, dann ein Commit mit der in der Aufgabe genannten Nachricht.
3. Vor dem Push am Phasenende: `git diff main...HEAD --stat` ansehen und den Diff nach persönlichen Angaben durchsuchen (Namen, E-Mail, `C:\Users\`, echte Daten). Dann `git push -u origin <branch>`.
4. Kein Merge durch Ausführende. Gemergt wird nach Abnahme durch den Nutzer. Kein Force-Push, kein Löschen von Branches, kein Umschreiben der Historie ohne Rückfrage.

## Kurzbefehle

Alle Befehle aus dem Repo-Stamm `C:\Projekte\riff-forge`, PowerShell.

- `CONFIGURE`: `cmake --preset default`
- `BUILD-CORE`: `cmake --build --preset debug --target RiffCoreTests`
- `TEST-CORE "[tag]"`: `build\Debug\RiffCoreTests.exe "[tag]"`
- `BUILD-APP`: `cmake --build --preset debug --target RiffAppTests`
- `TEST-APP "[tag]"`: `build\Debug\RiffAppTests.exe "[tag]"`
- `TEST-ALL`: `cmake --build --preset debug; ctest --preset debug`

Weichen die Ausgabepfade ab (der Build-Log nennt sie), gilt der Pfad aus dem Log. „Rot prüfen“ heißt: Test bauen und ausführen, er schlägt fehl oder kompiliert nicht, weil das Geprüfte fehlt. „Grün prüfen“ heißt: derselbe Befehl meldet `All tests passed`.

## Skills für Ausführende

- Je Aufgabe: `superpowers:test-driven-development`, vor „fertig“ `superpowers:verification-before-completion`.
- Bei Fehlern: `superpowers:systematic-debugging`.
- JUCE- und Bibliotheks-APIs: Header in `build/_deps/juce-src/modules` lesen oder aktuelle Doku über Context7 abrufen. Nicht aus dem Gedächtnis.
- Oberfläche: `impeccable` in P7.9.

## Freigaben durch den Nutzer

| Wann | Was |
|---|---|
| P0.2 | Lizenzlage JUCE/ASIO zur Kenntnis (Ergebnis des Prüfschritts) |
| P5.6 | Zustimmung zur Installation von MuseScore für die MusicXML-Prüfung |
| P7.1 | Freigabe der UI-Skizze, bevor Oberfläche gebaut wird |
| P7.10 | Hörprüfung der Referenz-Riffs und der erzeugten Riffs, Cubase-Prüfung, Abnahme Version 1 |
| jedes Phasenende | Abnahme und Merge |

## Ausführende

`[Opus]` für musikalisch, algorithmisch oder architektonisch prägende Aufgaben, `[Sonnet]` für klar umrissene, mechanische. Die Markierung steht in jeder Aufgabenüberschrift.

| Phase | Aufgaben | Opus | Sonnet |
|---|---|---|---|
| 0 | 2 | 0 | 2 |
| 1 | 6 | 2 | 4 |
| 2 | 9 | 7 | 2 |
| 3 | 8 | 5 | 3 |
| 4 | 10 | 8 | 2 |
| 5 | 6 | 1 | 5 |
| 6 | 5 | 2 | 3 |
| 7 | 10 | 4 | 6 |
| Summe | 56 | 29 | 27 |

## Nach Version 1: Reihenfolge der übrigen 14 Genres

Vorschlag, geordnet nach Wiederverwendung vorhandener Regeln. Jedes Genre ist eine Preset-Datei; neue Regeln sind in Klammern genannt.

1. Death Metal, 2. Deathcore, 3. Metalcore (alle aus Tremolo, Pedal und Breakdown von Version 1).
4. Heavy Metal, 5. Black Metal (offenes Tremolo, Sextuple-Feel), 6. Doom (lange Dauern, Quarter-Feel), 7. Nu Metal.
8. Hardcore Punk, 9. Punk, 10. Rock.
11. Blues (nutzt `pitch.rootPlan` für das 12-Takt-Schema), 12. Funk (nutzt `Dead`, `swingPermille`, Akkordformen 9/Dom7 als Daten).
13. Math Rock (nutzt Taktwechsel und Tapping), 14. Post-Rock (Tremolo-Swells brauchen eine Dynamikspur; einzige Stelle mit absehbarer Modellerweiterung).

Version 1 belegt die Aufnahmefähigkeit mit einem vierten Test-Preset, das ohne Codeänderung lädt und erzeugt (P4.10). Im Modell sind dafür schon vorhanden: Akkordformen als Daten, Grundtonplan je Takt, Dead Notes, Swing, beliebige Taktarten mit Gruppierung, Taktwechsel.

## Annahmen und unsichere Fakten

Diese Punkte hat der Plan entschieden oder nicht prüfen können. Jede Stelle hat im Plan einen Prüfschritt oder ein Kennzeichen.

1. JUCE 9.0.7, Catch2 v3.16.1, nlohmann/json v3.12.0 sind aus `C:\STRATA\cmake\Dependencies.cmake` übernommen, nicht gegen die Hersteller geprüft.
2. Lizenz: JUCE und das ASIO-SDK stehen vermutlich unter AGPL/GPL oder kommerzieller Lizenz. Der MIT-Quelltext bleibt MIT, eine weitergegebene EXE unterläge dann aber den Bedingungen von JUCE. Prüfschritt und README-Hinweis in P0.2.
3. JUCE-9-Signaturen (`juce_add_gui_app`, `MidiFile`, `AudioDeviceManager`, `DragAndDropContainer::performExternalDragDropOfFiles`, `dsp::Oversampling`, `parseXML`, `PropertiesFile`) sind aus älteren JUCE-Versionen bekannt und für 9 nicht bestätigt. Jede Nutzung hat einen Prüfschritt.
4. Text-Exporte (ASCII-TAB, MusicXML), Notenschreibweise und die Zeitliste liegen JUCE-frei in `riffcore`, weil sie reine Funktionen des Modells sind. Dateien schreiben, MIDI-Datei und Drag-and-drop liegen in der App.
5. LHL-Synkopenmaß und WNBD sind nach der gängigen Formulierung definiert und an der Son-Clave von Hand nachgerechnet (LHL 4, WNBD 14/5). Abgleich mit den Papern in P2.2.
6. Die Sioros-Verschiebung ist als Arbeitsdefinition formuliert (Onset um einen Rasterschritt auf eine schwächere Position vorziehen). Abgleich mit dem Paper in P2.5.
7. Naht-Verhalten: Die Research nennt „aligned/denied/blended“ nach Lucas ohne Definition. Der Plan setzt die Arbeitsdefinitionen `Cut`, `Pad`, `Blend`. Abgleich mit Lucas in P2.8; nur `Cut` ist durch Research Abschnitt 4 gedeckt.
8. Das Drum-Muster je Time Feel ist aus der Research-Zusammenfassung abgeleitet (Snare-Periode = 2 Schläge geteilt durch den Feel-Faktor). Abgleich mit Garza in P4.4.
9. Proportionen der Schemata (ABB als 2+1+1, A' ändert das letzte Viertel) sind `PRAXIS`; Easley nennt in der Research nur Namen und Häufigkeit von AA'.
10. Zielbereiche der Messwerte stammen aus selbst komponierten Referenz-Riffs (`PRAXIS-REF`). Die Riffs komponiert ein KI-Agent; maßgeblich ist die Hörprüfung des Nutzers in P7.10. Lehnt er sie ab, werden Riffs und Bereiche neu erstellt.
11. Die Research enthält kein Thrash-Tempo, kein Djent-Tempo und keine Stimmungen. Diese Defaults sind `PRAXIS`.
12. Easleys Grundtonschritte (b2, Tritonus, kleine Terz) stammen aus Hardcore. Ihre Übertragung auf Thrash ist `PRAXIS` und so gekennzeichnet.
13. Spielbarkeitsgrenzen (Spannweite, Anschläge pro Sekunde je Niveau) und alle Solver-Gewichte sind `PRAXIS`; die Quellen belegen nur das Verfahren.
14. Alle Klangparameter der Saite, der Verzerrung und der Drums sind `PRAXIS`.
15. MIDI drückt Palm-Mute und Akzent in Version 1 nur über Anschlagstärke aus (einstellbar). Keyswitches für Gitarren-Plugins sind nicht geplant; Vorschlag für später.
16. Skalen- und Akkorddefinitionen, Standardstimmungen und General-MIDI-Noten gelten als `DEF` und haben keine Research-Quelle.
17. „Einfache Zellbearbeitung“ aus dem Design ist ausgelegt als: Palm-Mute umschalten, Akzent umschalten, Note zu Pause, Ton um Halbtöne verschieben (P4.3).
18. „Nur ein Takt neu“ ist bei Polymeter nicht verfügbar, weil der Zyklus Taktgrenzen überschreitet. Die Oberfläche sperrt die Funktion dort.
19. Presets liegen als Dateien neben der EXE (`presets/`) und werden über „Presets neu laden“ eingelesen. Ein Editor für die Zellbibliothek in der Oberfläche ist nicht Teil von Version 1.
20. Schwellen der Metrik-Tests (mindestens 80 % der Seeds je Messwert im Zielbereich) und der Genre-Tests sind `PRAXIS`.
21. „Töne festhalten“ heißt: je Takt dieselben Töne in derselben Reihenfolge; der neue Rhythmus hat je Takt gleich viele Anschläge. Dehnbare Pedalstrecken sind nicht geplant.
22. Eine Parameteränderung behält die Schritte des Rezepts und spielt sie über der neuen Startanfrage ab; Schritte, die nicht mehr passen, werden mit Hinweis übersprungen. Handbearbeitungen stehen immer am Ende und gehen bei Neu-Erzeugen oder Variation verloren (mit Rückfrage).
23. Bei festem Anschlagsmodell „nur Abschlag“ begrenzt die Abschlag-Grenze die kürzeste Note; so entsteht kein Riff über der Grenze.
24. Für die Hörprüfung rendert ein Test die Referenz- und Golden-Riffs als WAV nach `build/samples/audio` (nicht im Repo). Ein Riff-Import in die App ist nicht Teil von Version 1.
25. Die Adresse der MusicXML-4.0-Spezifikation ist aus dem Gedächtnis angegeben und wird in P5.4 geprüft.
26. Das Kennzeichen `DEF` und das Feld `basis` (Quelle der Regel, wenn nur die Zahl Praxis ist) sind Ergänzungen dieses Plans zur Vorgabe „Quelle oder Praxis-Default“.
