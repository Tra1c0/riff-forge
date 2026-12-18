# Phase 4: Pipeline, Kopplung, Genres

Teil von `2026-12-18-riff-forge-v1.md`. Dort stehen Global Constraints, Quellen, Kurzbefehle und Git-Ablauf.

**Branch:** `phase-4-pipeline-genres`
**Ergebnis:** `generate` liefert für die drei Modi vollständige Riffs. Sperren und gezieltes Neu-Erzeugen arbeiten in beide Richtungen. Jeder Zustand ist ein abspielbares Rezept. Die Presets Thrash, Slam und Djent liegen mit Quellen vor, ihre Zielbereiche stammen aus selbst komponierten Referenz-Riffs, und Golden-Dateien sichern den Stand.

---

### P4.1 [Opus]: Pipeline `generate` für drei Modi

**Files:** Create `core/include/riffcore/Generate.h`, `core/src/Generate.cpp`. Test `tests/core/GenerateTests.cpp`, `tests/core/GeneratePropertyTests.cpp`.

**Interfaces:**
- Consumes: alles aus Phase 2 und 3.
- Produces:

```cpp
enum class Mode { RhythmOnly, PitchOnly, Coupled };
struct Request { Mode mode = Mode::Coupled; Params params; SeedSet seeds; bool operator== (const Request&) const = default; };
struct Layers { RhythmLayer rhythm; PitchLayer pitch; bool hasPitch = false; };
struct Result { Riff riff; Layers layers; Metrics metrics; PlayabilityReport playability; };
struct Prepared { Params params; std::vector<Bar> bars; Tick minIoi = 0; };
Prepared prepare (const Request&, Explanation&);
Result generate (const Request&, const Preset&);
Result finish (const Layers&, const Request&, const Preset&, Explanation explanation,
               const Riff* keepFingeringFrom = nullptr, std::span<const std::uint8_t> frozen = {});
bool sameMusic (const Riff&, const Riff&);      // everything except explanation
```

Ablauf:
1. `prepare`: `sanitize (params)`; `bars = layoutBars (barSigs, riffBars)`; passt `rhythm.grid` zu einer Taktart nicht (`gridFitsMeter`), wird es 240 (`rhythm.gridAdjusted`); `minIoi = minIoiTicks (bpm, maxAlternateNpsX10)`, bei `technique.picking == Down` stattdessen mit `maxDownpickNpsX10` (ein reines Abschlag-Riff erhält so keine Noten über der Abschlag-Grenze; Eintrag `rhythm.downpickLimit`).
2. Rhythmus: `Coupled` und `RhythmOnly`: `buildRhythmLayer`. `PitchOnly`: `uniformGridLayer`.
3. Töne: `Coupled` und `PitchOnly`: `assignPitches`. `RhythmOnly`: keine.
4. `finish`: `realizeEvents` -> `solveFretboard` -> `applyArticulation` -> `decorateTechnique` mit `substream (seeds.pitch, Stage::Technique, 0)` -> `assignPicking` -> Drums (leer bis P4.4) -> `analyzePlayability` -> `computeMetrics`. Mit `keepFingeringFrom` und `frozen` übernehmen eingefrorene Ereignisse Saite und Bund aus dem alten Riff (gleicher Index).
5. Hart: Meldet `analyzePlayability` eine `Span`-, `MaxFret`- oder `Unsolved`-Verletzung, ist das ein Programmfehler (Solver und Ambitus verhindern sie); `generate` bricht dann nicht ab, sondern schreibt `pipeline.playabilityDefect` in die Erklärung. Die Eigenschaftstests verlangen, dass dieser Eintrag nie vorkommt.
6. `Riff` erhält `bars`, `instrument`, `bpm`, `explanation`, `engineVersion`.

- [ ] **Schritt 1: Tests schreiben** (Tag `[generate]`, Preset `rhythm-test.json`): `Coupled`: jedes Ereignis hat Noten mit Saite und Bund; `RhythmOnly`: kein Ereignis hat Noten, `layers.hasPitch == false`; `PitchOnly`: Anschläge gleichmäßig im Raster; zweimal `generate` mit derselben Anfrage: `Result` in allen Teilen gleich einschließlich Erklärung; anderes `seeds.pitch`: Anschläge, Dauern und Akzente gleich, mindestens ein Ton anders (über Seeds 1..20 mindestens einmal); anderes `seeds.rhythm`: der Eintrag `pitch.cell` hat dieselben Grade; die Erklärung enthält je einen Eintrag `form.schema`, `type.chosen`, mindestens einen `rhythm.cell`, `pitch.cell`, `fretboard.solved`, jeder mit nicht leerem `source`; unsaubere Parameter (BPM 9000, Raster 7) ergeben ein gültiges Riff.
- [ ] **Schritt 2: Eigenschaftstests schreiben** (Tag `[property]`). Für Seeds 1..200, die Modi, und die Fälle {Default}, {7/8 x4}, {5/4 x2}, {4/4, 7/8 im Wechsel}, {BPM 40, Beginner}, {BPM 300, Beginner}, {8 Saiten `E1 B1 E2 A2 D3 G3 B3 E4`, `rootMidi = 24`}, {`ambitusHigh = 36`, `maxFret = 5`}, {Polymeter 23 Schritte über 8 Takte}, {jeder feste Riff-Typ}:
  - `checkInvariants (riff)` ist leer.
  - Ohne Polymeter reicht kein Ereignis über eine Taktgrenze; mit Polymeter endet keines nach `riff.length()`.
  - `playability.playable()` ist wahr und es gibt keinen Eintrag `pipeline.playabilityDefect`.
  - Jeder Anschlagsabstand ist >= `minIoi`.
  - Der Aufruf endet (kein Test läuft länger als 60 s insgesamt).
- [ ] **Schritt 3: Rot prüfen.** **Schritt 4: Implementieren.** **Schritt 5: Grün prüfen** mit `TEST-CORE "[generate],[property]"`.
- [ ] **Schritt 6: Commit.** `git commit -m "Add generation pipeline for rhythm-only, pitch-only and coupled modes"`

---

### P4.2 [Opus]: Sperren und gezieltes Neu-Erzeugen (Kopplung in beide Richtungen)

**Files:** Modify `core/include/riffcore/Generate.h`, `core/src/Generate.cpp`. Test `tests/core/RegenerateTests.cpp`.

**Interfaces:**
- Consumes: `generate`, `finish`, `assignPitches`, `buildRhythmLayer`, `forceOnsetCount`, `weightAt`.
- Produces:

```cpp
struct RegenScope { bool rhythm = false; bool pitch = false; int bar = -1;       // bar -1 = whole riff
                    bool operator== (const RegenScope&) const = default; };
struct Outcome { Request request; Result result; std::vector<std::string> notices; };
Outcome regenerate (const Request&, const Result& current, RegenScope, std::uint64_t newSeed, const Preset&);
```

„Gesperrt“ ist, was der Bereich nicht nennt. Regeln:

- **Alles neu** (`rhythm && pitch`, ganzes Riff): beide Seeds = `newSeed`, `generate`.
- **Töne neu, Rhythmus gesperrt** (R -> P): `seeds.pitch = newSeed`. `current.layers.rhythm` bleibt unverändert, auch wenn es durch frühere Schritte verändert wurde. `assignPitches`, dann `finish`. Eintrag `regen.pitchForLockedRhythm`.
- **Rhythmus neu, Töne gesperrt** (P -> R). Verlangt `current.layers.hasPitch`; sonst wie „nur Rhythmus neu“ mit `generate`.
  1. `N_b` = Zahl der Anschläge je Takt im aktuellen Riff. Die Tonfolge je Takt (die `PitchSlot`-Einträge in Reihenfolge) bleibt.
  2. 16 Kandidaten k = 0..15: `buildRhythmLayer` mit `seeds.rhythm = newSeed + k`. Je Takt `forceOnsetCount` auf `N_b` mit `substream (newSeed + k, Stage::Coupling, Takt)`. Scheitert ein Takt, ist der Kandidat ungültig.
  3. Bewertung eines gültigen Kandidaten (Research Abschnitt 7, Zahlen `PRAXIS`): Summe über alle Anschläge. `Stärke` = Gewicht der Position minus kleinstes Gewicht im Takt. `d = (strongBeatStabilityPermille - 500) / 100`. Rolle Pedal oder Root: `+ Stärke * d`. Rolle Break oder Chord: `- Stärke * d`. Dazu `+5`, wenn (Accent gesetzt) gleich (Rolle ist Break oder Chord) ist.
  4. Es gewinnt die höchste Bewertung, bei Gleichstand das kleinere k. `seeds.rhythm = newSeed + k`. Die Töne werden je Takt in Reihenfolge auf die neuen Anschläge gelegt. `finish`.
  5. Kein gültiger Kandidat: Ergebnis unverändert, Hinweis `regen.p2r.noFit` in `notices`.
  6. Polymeter: Schritt 2 ohne `forceOnsetCount`; die Töne werden zyklisch zugeordnet (`neu[i] = alt[i mod Anzahl alt]`, S-LUCAS2018: getrennte Zyklen).
  7. Eintrag `regen.rhythmForLockedPitch` mit `candidates`, `chosen`, `score`.
- **Ein Takt neu** (`bar >= 0`). Bei Polymeter: unverändert, Hinweis `regen.barUnavailablePolymeter`. Sonst wird ein Ein-Takt-Auftrag gebildet: `riffBars = 1`, `barSigs` = Taktart dieses Takts, `form.schema = Loop`, `form.ending = None`, `rhythm.riffType` = Typ des Slots, in dem der Takt beginnt, beide Seeds = `newSeed`.
  - `rhythm` im Bereich: Rhythmusschicht des Ein-Takt-Auftrags ersetzt die Anschläge des Takts. Sind die Töne gesperrt (`pitch` nicht im Bereich), wird wie bei P -> R mit `forceOnsetCount` auf die alte Zahl gebracht und die alte Tonfolge übernommen; scheitert das, unverändert mit `regen.p2r.noFit`.
  - `pitch` im Bereich: `assignPitches` für die (neuen oder alten) Anschläge des Takts mit dem Ein-Takt-Auftrag; die Einträge ersetzen die des Takts.
  - `finish` mit `keepFingeringFrom = &current.riff` und `frozen` für alle Ereignisse außerhalb des Takts. Die übrigen Takte bleiben Note für Note gleich.
  - Eintrag `regen.bar` mit Taktnummer.

- [ ] **Schritt 1: Tests schreiben** (Tag `[regen]`), Preset `rhythm-test.json`, Ausgang `generate` mit Seeds 1/1: R -> P: `onset`, `duration` und Accent jedes Ereignisses gleich, über neue Seeds 2..20 mindestens einmal andere Töne; P -> R: je Takt dieselbe Folge der Notenmengen (`midi`) in derselben Reihenfolge, über neue Seeds 2..20 mindestens einmal andere Anschlagszeiten; P -> R mit `strongBeatStabilityPermille = 1000`: das mittlere Gewicht der Pedal-Positionen ist im Ergebnis mindestens so hoch wie im Mittel aller 16 Kandidaten (5 Ausgangsriffs); ein Takt neu (Takt 2 von 4, beides): Ereignisse der Takte 0, 1, 3 sind in `onset`, `duration`, Noten, Saite und Bund unverändert; ein Takt neu, nur Töne: Anschläge im Takt gleich; Polymeter und Takt neu: unverändert mit Hinweis; `RhythmOnly`-Ausgang und P -> R: verhält sich wie ein neuer Rhythmus; jedes Ergebnis besteht die Eigenschaften aus P4.1; `regenerate` zweimal mit gleichen Argumenten ergibt dasselbe.
- [ ] **Schritt 2: Rot prüfen.** **Schritt 3: Implementieren.** **Schritt 4: Grün prüfen** mit `TEST-CORE "[regen]"`.
- [ ] **Schritt 5: Commit.** `git commit -m "Add locking and partial regeneration in both coupling directions"`

---

### P4.3 [Opus]: Rezept, Variationen, Handbearbeitung, Projektdatei

**Files:** Create `core/include/riffcore/Recipe.h`, `core/src/Recipe.cpp`. Modify `core/include/riffcore/Json.h`, `core/src/Json.cpp`. Test `tests/core/RecipeTests.cpp`.

**Interfaces:**
- Consumes: `regenerate`, `finish`, `applyRhythmOp`, `applyPitchOp`, `candidateDegrees`, `solveFretboard`.
- Produces:

```cpp
struct RegenStep { RegenScope scope; std::uint64_t seed = 0; };
struct VariationStep { Op op; int slot = -1; };                     // slot -1 = whole riff
enum class EditKind { TogglePalmMute, ToggleAccent, MakeRest, Transpose };
struct EditStep { EditKind kind = EditKind::TogglePalmMute; int eventIndex = 0; int value = 0; };
using Step = std::variant<RegenStep, VariationStep, EditStep>;
struct Recipe { Request base; std::vector<Step> steps; };
int appendStep (Recipe&, const Step&);                              // returns number of edit steps removed
Outcome replay (const Recipe&, const Preset&);
Outcome applyVariation (const Request&, const Result&, const VariationStep&, const Preset&);
Result applyEdits (const Result&, std::span<const EditStep>, const Request&, const Preset&);

struct ProjectFile { std::string presetId; int engineVersion = kEngineVersion; Recipe recipe; std::optional<Riff> cachedRiff; };
Json toJson (const ProjectFile&);
bool fromJson (const Json&, ProjectFile& out, std::vector<JsonError>& errors);
```

Regeln:
- **Rezept:** Der Zustand der App ist ein Rezept. `replay` führt `generate (base)` aus und wendet die Schritte der Reihe nach an. Gleiche Eingabe ergibt dasselbe Ergebnis. Rückgängig heißt: letzten Schritt entfernen und neu abspielen.
- **Ordnung:** Handbearbeitungen stehen immer am Ende. `appendStep` mit einem `RegenStep` oder `VariationStep` entfernt vorher alle `EditStep` und meldet ihre Zahl (die Oberfläche fragt in P7 vorher nach).
- **Variation Rhythmus** (`isRhythmOp`): Der Operator wirkt auf die Anschläge des Slots (bei -1 und bei Polymeter auf das ganze Riff) über `applyRhythmOp`. Die Töne des Bereichs werden in Reihenfolge neu zugeordnet; hat der Bereich danach mehr Anschläge, läuft die alte Tonfolge zyklisch weiter. Danach `finish`. Eintrag `variation.<opName>` mit `slot` und `a`.
- **Variation Tonhöhe:** Die Grade der Anschläge mit Rolle Break oder Chord im Bereich bilden eine `PitchCell`; `applyPitchOp` mit den Kandidaten aus `candidateDegrees`; zurückschreiben; `finish`.
- Nicht anwendbar (`nullopt`, leerer Bereich, `RhythmOnly` bei Tonhöhen-Operator): Ergebnis unverändert, Hinweis `variation.notApplicable`. `replay` überspringt den Schritt und nennt ihn in `notices`.
- **Handbearbeitung** (am fertigen Riff, in Reihenfolge): `TogglePalmMute` und `ToggleAccent` kippen das Kennzeichen; `MakeRest` entfernt das Ereignis; `Transpose` addiert `value` Halbtöne auf alle Noten des Ereignisses und löst nur dieses Ereignis neu (alle anderen eingefroren). Danach `assignPicking`, `analyzePlayability`, `computeMetrics`. Ungültiger Index: Schritt wird übersprungen. Eintrag `edit.<kind>`.
- **Projektdatei:** `{"format":"riff-forge-project","version":1,"engineVersion":1,"presetId":"thrash","recipe":{"base":{...},"steps":[{"type":"regen",...}]},"cachedRiff":{...}}`. Unbekanntes Format, höhere `version` oder kaputtes JSON: Fehler mit Pfad, keine Ausnahme.

- [ ] **Schritt 1: Tests schreiben** (Tag `[recipe]`): `replay` eines Rezepts ohne Schritte gleicht `generate (base)`; ein Rezept mit den Schritten {Töne neu, Seed 5}, {`RhRotate 1`, Slot 0}, {Takt 2 neu, Seed 9}, {`PiRetrograde`, Slot -1}, {TogglePalmMute an Ereignis 0}, schrittweise live aufgebaut über `regenerate`/`applyVariation`/`applyEdits`, ergibt denselben Riff wie `replay`; Entfernen des letzten Schritts und `replay` ergibt den Zustand davor; `RhRotate 1` gefolgt von `RhRotate -1` auf demselben Slot stellt Anschläge und Töne wieder her; `appendStep` mit einem `RegenStep` nach zwei `EditStep` liefert 2 und das Rezept hat keine Handbearbeitung mehr; `Transpose +1` ändert genau ein Ereignis und lässt Saite/Bund aller anderen gleich; `MakeRest` verringert die Ereigniszahl um 1; ein nicht anwendbarer Operator hinterlässt das Ergebnis gleich und einen Hinweis; jedes Ergebnis besteht die Eigenschaften aus P4.1 (50 Zufallsrezepte mit je 6 Schritten aus `Rng (3, 3)`); `fromJson (toJson (projekt))` ergibt dasselbe Projekt; `{"format":"etwas-anderes"}` liefert einen Fehler mit `path == "format"`; eine Datei mit `"version": 2` liefert einen Fehler; abgeschnittenes JSON wirft nicht (Review Focus 4).
- [ ] **Schritt 2: Rot prüfen.** **Schritt 3: Implementieren.** **Schritt 4: Grün prüfen** mit `TEST-CORE "[recipe]"`.
- [ ] **Schritt 5: Commit.** `git commit -m "Add replayable recipes with variations, manual edits and project file"`

---

### P4.4 [Opus]: Drum-Guide

**Files:** Create `core/include/riffcore/Drums.h`, `core/src/Drums.cpp`. Modify `core/src/Generate.cpp` (Aufruf in `finish`). Test `tests/core/DrumsTests.cpp`.

**Interfaces:**
- Produces: `std::vector<DrumHit> buildDrumGuide (const RhythmLayer&, std::span<const Bar>, const Params&, Explanation&);`

Kein Drum-Generator: ein festes Muster je Time Feel, damit das Feel hörbar wird (Design). Regeln:
- Faktor f je Feel (S-GARZA2021: das Kick/Snare-Verhältnis bestimmt das Feel bei gleichem Tempo): Quarter 1/4, Half 1/2, Normal 1, Double 2, Triple 3, Quadruple 4, Sextuple 6, Octuple 8.
- Periode `P = 1920 / f` Ticks. Snare bei `P/2 + k * P`, Kick bei `k * P`. Bezugspunkt ist der Riffanfang bei Quarter und Half, sonst jeder Taktanfang (Schläge, die über das Taktende hinausliegen, entfallen). Diese Ableitung ist `PRAXIS` bis zum Prüfschritt.
- Kick im Unisono: Hat der Riff-Typ eines Slots `kickUnison` (Breakdown, S-GARZA2021) oder ist Polymeter aktiv (S-LUCAS2018, siehe Prüfschritt), liegt die Kick dort auf jedem Gitarrenanschlag statt im Raster.
- Hi-Hat (`PRAXIS`): alle 480 Ticks bei f <= 1, alle 960 Ticks bei f >= 2. Bei Polymeter immer alle 960 Ticks, durchlaufend im 4/4 (hörbare Verankerung, Anti-Ziel im Design).
- Crash auf Tick 0 statt der Hi-Hat.
- Anschlagstärken (`PRAXIS`): Kick 110, Snare 110, Hi-Hat 70, auf Schlägen 90, Crash 115.
- Sortierung nach `onset`, dann `voice`. Ein Eintrag `drums.pattern` mit `feel` und Quelle S-GARZA2021.

- [ ] **Schritt 1: Prüfschritt.** Garza 2021 (URL bei S-GARZA2021) lesen: Definition der Time Feels über das Verhältnis von Kick und Snare und die Lage der Snare je Feel. Weicht die Lage der Snare für ein Feel von der Formel ab, gilt Garza; Formel und Tests anpassen. Bestätigt Garza die Formel, wird ihre Kennzeichnung von `PRAXIS` auf S-GARZA2021 geändert. In Lucas 2018 nachsehen, ob die Kick dem Gitarrenzyklus folgt und Becken/Snare das 4/4 halten; wenn nicht belegt, bleibt die Polymeter-Regel `PRAXIS`.
- [ ] **Schritt 2: Tests schreiben** (Tag `[drums]`), ein Takt 4/4, sofern nicht anders genannt: Normal: Snare bei 960 und 2880, Kick bei 0 und 1920, 8 Hi-Hat-Positionen, davon die erste als Crash; Half: Snare bei 1920, Kick bei 0; Double: Snare bei 480, 1440, 2400, 3360, Kick bei 0, 960, 1920, 2880, Hi-Hat alle 960; Quadruple: Kick bei allen Vielfachen von 480, Snare bei 240 + 480k; Quarter über zwei Takte: Snare nur bei 3840; Breakdown: die Kick-Zeiten sind genau die Gitarrenanschläge; Polymeter mit Half über 8 Takte: Hi-Hat oder Crash auf jedem Viertel, Snare auf Schlag 3 jedes Takts, Kick auf jedem Gitarrenanschlag; 7/8 Normal: kein Schlag außerhalb des Takts; `generate` füllt `riff.drums` nicht leer; gleiche Eingabe, gleiches Ergebnis.
- [ ] **Schritt 3: Rot prüfen.** **Schritt 4: Implementieren.** **Schritt 5: Grün prüfen** mit `TEST-CORE "[drums],[property]"`.
- [ ] **Schritt 6: Commit.** `git commit -m "Add drum guide pattern per time feel"`

---

### Gemeinsame Vorgaben für P4.5 bis P4.7 (Genre-Presets)

- Format aus P1.6. Jeder Wert hat `source`; wo nur die Regel belegt ist, `PRAXIS` mit `basis`. Die Tabellen unten sind verbindlich; „P“ steht für `PRAXIS`. Weitere Werte, die der Ausführende für nötig hält, sind `PRAXIS` mit einer `note`, die den Grund nennt.
- Zellen stehen als Tokens. Die Tabellen nennen die Mindestmenge; weitere Zellen sind erlaubt, wenn sie als `PRAXIS` gekennzeichnet sind.
- `targets` bleibt in diesen Aufgaben leer und wird in P4.8 gefüllt.
- Je Preset ein Testfile `tests/core/Preset<Name>Tests.cpp` mit Tag `[genre]`. Für jedes Preset gilt zusätzlich zu den genannten Tests: Laden ohne Fehler; die Eigenschaften aus P4.1 für Seeds 1..200 in allen drei Modi und für 6, 7 und 8 Saiten.
- Schwellen in den Genre-Tests sind `PRAXIS` und weit gewählt. Verfehlt der Generator eine Schwelle, werden Gewichte im Preset angepasst, nicht die Schwelle.

---

### P4.5 [Opus]: Preset Thrash

**Files:** Create `presets/genres/thrash.json`. Test `tests/core/PresetThrashTests.cpp`.

| Pfad | Wert | Quelle |
|---|---|---|
| `id`, `name` | `thrash`, „Thrash Metal“ | — |
| `global.bpm`, `tempoRange` | 180, [140, 220] | P (die Research nennt kein Thrash-Tempo) |
| `global.feel` | Normal | P, basis S-GARZA2021 |
| `global.riffBars`, `global.repeats` | 4, 4 | S-EASLEY2015 (Note: Hardcore-Korpus) |
| `global.instrument` | 6 Saiten, `E2 A2 D3 G3 B3 E4` | P (Stimmungen laut Research ohne Quelle) |
| `rhythm.grid` | 240 | P |
| `rhythm.gallopPermille` | 350 | P, basis S-PG-THRASH |
| `rhythm.accentPermille` | 300 | P |
| `rhythm.variationStrength` | 300 | P |
| `pitch.scaleId` | `aeolian` | P, basis S-LILJA |
| `pitch.outOfScalePermille` | 400 | P, basis S-WIKI-THRASH (Chromatik) |
| `pitch.intervalWeights` | Index 1 und 6: 1600; Index 3: 1300; sonst 1000 | P, basis S-WIKI-THRASH (Tritonus, verminderte Intervalle); Note: kleine Terz aus S-EASLEY2015, Übertragung von Hardcore |
| `pitch.pedalPermille`, `pedalOpen` | 650, true | P, basis S-GARZA2021 |
| `pitch.chordId`, `chordOn` | `power5`, Breaks | P, basis S-EASLEY2015 |
| `pitch.strongBeatStabilityPermille` | 800 | P (Research Abschnitt 7) |
| `technique.palmMute` | PedalOnly | P, basis S-WIKI-THRASH |
| `technique.picking` | Auto | P, basis S-WIKI-THRASH (Downpicking) |
| `playability.level` | Advanced | P (Sechzehntel bei 180 BPM sind 12 Anschläge je Sekunde; der Tempobereich reicht bis 220 BPM) |
| `riffTypeWeights.Normal` | PedalTone 500, StraightOpen 250, Compound 150, Tremolo 100 | P, basis S-GARZA2021 |
| `riffTypeWeights.Double` | PedalTone 400, WeakBeatSyncopation 350, Tremolo 250 | P, basis S-GARZA2021 |
| `schemaWeights` | AAPrime 400, AAAB 250, ABB 200, Sequence 150 | P, basis S-EASLEY2015 (AA' am häufigsten) |

Zellen: `gallop` `8 16 16` (gallop; PedalTone; S-PG-THRASH), `revgallop` `16 16 8` (gallop; PedalTone; S-PG-THRASH), `eighths` `8 8` (straight; PedalTone, StraightOpen, WeakBeatSyncopation; S-WIKI-THRASH für gedämpfte Achtel im Downpicking), `sixteenths` `16 16 16 16` (tremolo; PedalTone, Tremolo; P), `quarter` `4` (long; StraightOpen, LongDurations; P), `push` `8d 8d 8` (sync; WeakBeatSyncopation, StraightOpen; P).

- [ ] **Schritt 1: Tests schreiben:** gemeinsame Tests; Seeds 1..200, `Coupled`, Default: alle Ereignisse mit Rolle Pedal tragen PalmMute, keines mit Rolle Break; in mindestens 30 % der PedalTone-Riffs kommt eine Gallop-Zelle vor (aus der Erklärung gezählt); in jedem Riff mit Gallop-Zelle hat das Sechzehntel-Paar die Anschläge Down, Up; in mindestens 50 % der Riffs liegt ein Ton eine kleine Sekunde oder einen Tritonus über dem Grundton; kein Riff hat eine `DownpickSpeed`- oder `AlternateSpeed`-Verletzung; jeder Erklärungseintrag hat ein `source`, das im Register steht oder ein Kennzeichen ist.
- [ ] **Schritt 2: Rot prüfen.** **Schritt 3: Preset schreiben.** **Schritt 4: Grün prüfen** mit `TEST-CORE "[genre],[preset]"`.
- [ ] **Schritt 5: Commit.** `git commit -m "Add thrash preset with sources"`

---

### P4.6 [Opus]: Preset Brutal Death/Slam mit Breakdowns

**Files:** Create `presets/genres/slam.json`. Test `tests/core/PresetSlamTests.cpp`.

| Pfad | Wert | Quelle |
|---|---|---|
| `id`, `name` | `slam`, „Brutal Death / Slam“ | — |
| `global.bpm`, `global.feel` | 160, Half | S-RIFFHARD (gefühlt 80 BPM liegt in 60–95; Note: laut Research unverifiziert) |
| `tempoRange` | [120, 240] | S-RIFFHARD (Slams gefühlt 60–95, Blasts 180–240) |
| `global.riffBars`, `global.repeats` | 4, 4 | P, basis S-HUDSON2021 (Module 2/4/8) |
| `global.instrument` | 7 Saiten, `B1 E2 A2 D3 G3 B3 E4` | P |
| `rhythm.grid` | 240 | P |
| `rhythm.restPermille` | 200 | P, basis S-GARZA2021 (Breakdown mit Pausen) |
| `rhythm.accentPermille` | 250 | P |
| `pitch.scaleId` | `chromatic` | P, basis S-PG-MORT (atonal) |
| `pitch.intervalWeights` | Index 1 und 6: 1600; sonst 1000 | P, basis S-WIKI-DEATH |
| `pitch.stepWeights` | Index 1: 1400; Index 0: 600; übrige wie Default | P, basis S-WIKI-DEATH (chromatische Folgen) |
| `pitch.pedalPermille`, `pedalOpen` | 800, true | P, basis S-WIKI-DEATHCORE (wiederholte gedämpfte Leersaiten) |
| `pitch.ambitusHigh` | 8 | P |
| `pitch.chordId`, `chordOn` | `power5`, Accents | P |
| `technique.palmMute` | AllButAccents | P, basis S-GARZA2021 |
| `playability.level` | Intermediate | P |
| `riffTypeWeights.Half` | Breakdown 700, LongDurations 150, PedalTone 150 | P, basis S-GARZA2021, S-WIKI-SLAM |
| `riffTypeWeights.Normal` | PedalTone 400, Tremolo 300, Breakdown 300 | P, basis S-GARZA2021 |
| `riffTypeWeights.Quadruple` | Tremolo 800, PedalTone 200 | P, basis S-GARZA2021, S-WIKI-DEATH (Tremolo mit Palm-Mute) |
| `schemaWeights` | AAPrime 400, AAAB 300, ABB 300 | P, basis S-EASLEY2015 |

Zellen: `chug` `8 8` (break; Breakdown, PedalTone; P, basis S-WIKI-DEATHCORE), `chug-gap` `8 8 r8 8` (break; Breakdown; P, basis S-GARZA2021), `stab` `16 16 r8` (break; Breakdown; P), `hold` `4 r4` (break; Breakdown; P), `three-three-two` `8d 8d 8` (break; Breakdown, PedalTone; P), `drag` `8t 8t 8t` (break; Breakdown; P), `long` `2` (long; LongDurations; P), `sixteenths` `16 16 16 16` (tremolo; Tremolo, PedalTone; P, basis S-WIKI-DEATH).

„Breakdown-Generator“: `form.breakdown = true` erzwingt den Typ Breakdown in jedem Preset; in diesem Preset ist er über die Gewichte bei Half ohnehin der Normalfall.

- [ ] **Schritt 1: Tests schreiben:** gemeinsame Tests; Default, Seeds 1..200: mindestens 60 % der Riffs haben Typ Breakdown; jedes Breakdown-Riff enthält mindestens eine Pause und mindestens ein Staccato; in Breakdown-Riffs liegt auf jedem Gitarrenanschlag eine Kick und die Snare auf Schlag 3; mindestens 70 % der Ereignisse eines Breakdown-Riffs tragen PalmMute; mit `global.feel = Quadruple`, 200 BPM, Advanced: mindestens 60 % Tremolo-Riffs mit Sechzehnteln; dasselbe mit Intermediate: Tremolo mit Achteln und Eintrag `type.tremolo.slowed`; mit `form.breakdown = true` und Feel Normal: alle Riffs Breakdown.
- [ ] **Schritt 2: Rot prüfen.** **Schritt 3: Preset schreiben.** **Schritt 4: Grün prüfen** mit `TEST-CORE "[genre],[preset]"`.
- [ ] **Schritt 5: Commit.** `git commit -m "Add brutal death/slam preset with breakdowns"`

---

### P4.7 [Opus]: Preset Djent/Prog mit Polymeter und Hypermeter

**Files:** Create `presets/genres/djent.json`. Test `tests/core/PresetDjentTests.cpp`.

| Pfad | Wert | Quelle |
|---|---|---|
| `id`, `name` | `djent`, „Djent / Progressive Metal“ | — |
| `global.bpm`, `tempoRange` | 130, [90, 170] | P (die Research nennt kein Djent-Tempo) |
| `global.feel` | Half | P |
| `global.riffBars` | 8 | S-LUCAS2018 (Hypermeter 8/16/32 Takte) |
| `global.repeats` | 2 | P |
| `global.instrument` | 7 Saiten, `B1 E2 A2 D3 G3 B3 E4` | P, basis S-WIKI-DJENT (Extended Range) |
| `rhythm.grid` | 240 | P |
| `rhythm.polymeter`, `rhythm.seam` | true, Cut | S-LUCAS2018 (Seam: Research Abschnitt 4) |
| `rhythm.cycleSteps` | 23 | P, basis S-LUCAS2018 (Note: Lucas nennt Zyklen von 6, 7, 9, 23 Schlägen; die Einheit Sechzehntel ist `PRAXIS`) |
| `rhythm.cycleRotation` | 0 | P, basis S-LUCAS2018 |
| `rhythm.cellRepeatPermille` | 300 | P |
| `pitch.scaleId` | `phrygian` | P |
| `pitch.pedalPermille`, `pedalOpen` | 800, true | P, basis S-WIKI-DJENT |
| `pitch.pitchCycleLength` | 0 | P, basis S-LUCAS2018 (Note: Werte > 0 trennen Tonhöhen- und Rhythmuszyklus) |
| `pitch.chordId`, `chordOn` | `power5`, Accents | P |
| `technique.palmMute` | PedalOnly | P, basis S-WIKI-DJENT |
| `playability.level` | Intermediate | P |
| `riffTypeWeights.Half` | PedalTone 600, WeakBeatSyncopation 250, Breakdown 150 | P, basis S-GARZA2021, S-WIKI-DJENT (Synkopen) |
| `riffTypeWeights.Normal` | PedalTone 600, WeakBeatSyncopation 400 | P, basis S-GARZA2021 |
| `schemaWeights` | AAPrime 400, AAAB 300, Sequence 300 | P, basis S-EASLEY2015 (gilt nur ohne Polymeter) |

Zellen (alle PedalTone, WeakBeatSyncopation, Breakdown): `three` `8d` (sync; P), `two` `8` (straight; P), `two-split` `16 16` (straight; P), `three-split` `8 16` (sync; P), `three-rest` `16 r8` (sync; P), `five` `8d 8` (sync; P). Additive Zellen der Längen 2 und 3 Sechzehntel füllen jeden ungeraden Zyklus.

`rhythm.syncopationTarget` bleibt -1; nach P4.8 darf ein mittlerer Wert aus den Referenz-Riffs gesetzt werden (`PRAXIS-REF`, basis S-WITEK2014).

- [ ] **Schritt 1: Tests schreiben:** gemeinsame Tests; Default, Seeds 1..100: Abstand der `cycleStarts` 5520 Ticks, sechs Starts über 8 Takte; jeder Anschlag an einem Zyklusanfang trägt Accent; Hi-Hat oder Crash auf jedem Viertel, Crash bei 0, Snare auf Schlag 3 jedes Takts; die Anschläge der zweiten Zykluskopie gleichen denen der ersten, um 5520 verschoben; `riffBars` 16 und 32 ergeben gültige Riffs; `cycleSteps` 7, 9, 17 und 29 ergeben gültige Riffs; `seam` Pad und Blend ergeben gültige Riffs; `pitchCycleLength = 5`: die Notenmenge von Ereignis i gleicht der von Ereignis i + 5; `rhythm.polymeter = false`: gültige Riffs mit einem Schema aus `schemaWeights`; ohne Polymeter in 7/8: gültig; 8 Saiten `F#1 B1 E2 A2 D3 G3 B3 E4`: gültig, Pedal auf Saite 0.
- [ ] **Schritt 2: Rot prüfen.** **Schritt 3: Preset schreiben.** **Schritt 4: Grün prüfen** mit `TEST-CORE "[genre],[preset]"`.
- [ ] **Schritt 5: Commit.** `git commit -m "Add djent/prog preset with polymeter over hypermeter"`

---

### P4.8 [Opus]: Referenz-Riffs und Zielbereiche

**Files:**
- Create: `tests/reference/thrash/ref-1.rifftext` … `ref-6.rifftext`, ebenso `tests/reference/slam/`, `tests/reference/djent/`
- Create: `tests/reference/README.md`
- Modify: `tools/riffcli/Main.cpp`, `presets/genres/*.json` (`targets`)
- Test: `tests/core/ReferenceTests.cpp`

**Interfaces:**
- Produces: `riffcli measure <datei.rifftext> [--preset <datei>]` (gibt die sechs Messwerte als `id=wert` je Zeile aus) und `riffcli targets <ordner> [--preset <datei>]` (gibt je Messwert `lo`, `hi` nach der Regel unten aus).

Vorgaben für die Referenz-Riffs:
- Selbst komponiert, im Format RiffText. Keine Übernahme aus Tabs, Transkriptionen oder Aufnahmen; kein Zitat erkennbarer Stücke. `tests/reference/README.md` sagt das in zwei Sätzen und nennt je Riff in einer Zeile, welche belegten Merkmale es zeigt.
- Je Genre 6 Riffs. Thrash und Slam 4 Takte 4/4, Djent 8 Takte 4/4. Stimmung und Tempo des Presets.
- Jedes Riff nutzt nur Merkmale, die für das Genre in der Research belegt sind:
  - Thrash: gedämpftes Pedal auf der tiefen Leersaite, Gallop und Reverse Gallop, Powerchords auf Akzenten, kleine Sekunde und Tritonus über dem Grundton, Schema AA' oder AAAB (S-WIKI-THRASH, S-PG-THRASH, S-GARZA2021, S-EASLEY2015).
  - Slam: Half-Feel, gedämpfte Leersaiten, Pausen, Staccato, chromatische Schritte, Schluss mit Akkord (S-GARZA2021, S-WIKI-DEATHCORE, S-PG-MORT, S-WIKI-SLAM).
  - Djent: Zyklus aus Zweier- und Dreiergruppen mit ungerader Länge, wiederholt über 8 Takte und am Ende abgeschnitten, gedämpftes Pedal, Akzent am Zyklusanfang (Zyklus S-LUCAS2018, S-WIKI-DJENT; Akzent `PRAXIS`, siehe Prüfschritt P2.8). Die sechs Riffs nutzen mindestens drei verschiedene Zykluslängen.
- Jedes Riff besteht `checkInvariants` und ist nach `analyzePlayability` mit dem Niveau des Presets spielbar.

Ableitung der Zielbereiche je Messwert aus den sechs Werten eines Genres: `lo = min - 0,15 * (max - min)`, `hi = max + 0,15 * (max - min)`. Mindest-Halbbreite um die Mitte: 0,25 bei `lhlPerBar` und `wnbd`, 0,1 bei den Entropien, 0,05 bei `grooveConsistency`, 1,0 bei `playabilityCostPerNote`. Untergrenze 0, bei `grooveConsistency` Obergrenze 1. Die Werte kommen mit `source: "PRAXIS-REF"` in `targets` des Presets, gerundet auf zwei Nachkommastellen.

Regel gegen Zurechtbiegen: Die Bereiche folgen aus den Riffs und werden nicht an den Generator angepasst. Verfehlt der Generator die Schwelle unten, werden zuerst Preset-Defaults nachgestellt (Gewichte, `syncopationTarget`, `densityPermille`, je mit `PRAXIS-REF`). Reicht das nicht, endet die Aufgabe mit einem Bericht an den Koordinator, welcher Messwert wie weit abweicht; die Schwelle wird nicht gesenkt und kein Referenz-Riff ausgetauscht.

- [ ] **Schritt 1: Tests schreiben** (Tag `[reference]`): jede Datei in `tests/reference` lädt, besteht `checkInvariants`, ist spielbar und hat die verlangte Taktzahl; je Genre liegen alle sechs Riffs mit allen Messwerten im Zielbereich des Presets; je Preset, Default-Parameter, `Coupled`, Seeds 1..200: für jeden Messwert liegen mindestens 80 % der Riffs im Zielbereich (`PRAXIS`-Schwelle); jedes Preset hat alle sechs Zielbereiche gesetzt.
- [ ] **Schritt 2: Rot prüfen.**
- [ ] **Schritt 3: `riffcli measure` und `riffcli targets` implementieren.**
- [ ] **Schritt 4: Die 18 Riffs komponieren, README schreiben.**
- [ ] **Schritt 5: Zielbereiche mit `riffcli targets` berechnen und in die Presets eintragen.**
- [ ] **Schritt 6: Grün prüfen** mit `TEST-CORE "[reference],[preset]"`. Bei Verfehlen der 80 %: Regel gegen Zurechtbiegen befolgen.
- [ ] **Schritt 7: Commit.** `git commit -m "Add self-composed reference riffs and derived metric targets"`

---

### P4.9 [Sonnet]: Golden-Dateien und `riffcli gen`

**Files:** Modify `tools/riffcli/Main.cpp`. Create `tests/golden/*.rifftext`, `tests/golden/*.explain.txt`. Test `tests/core/GoldenTests.cpp`.

**Interfaces:**
- Produces:
  - `riffcli gen --preset <datei> --seed <n> [--pitch-seed <m>] [--mode coupled|rhythm|pitch] [--set <pfad>=<json>]... [--explain]` schreibt RiffText auf die Standardausgabe; mit `--explain` danach je Erklärungseintrag eine Zeile `stage ruleId [source] bar key=value ...`.
  - `riffcli golden --dir <ordner> [--update]` erzeugt alle Golden-Fälle; ohne `--update` vergleicht es und endet mit 1 bei Abweichung.
  - `presets/sources.json` wird relativ zur Preset-Datei gefunden (`../sources.json`) oder mit `--sources`.

Golden-Fälle: je Preset `thrash`, `slam`, `djent`: `Coupled` mit Seeds 1, 2, 3; `RhythmOnly` und `PitchOnly` mit Seed 1. Dateiname `<preset>-<mode>-seed<n>.rifftext`; für `Coupled` Seed 1 zusätzlich `<preset>-coupled-seed1.explain.txt`. Zusammen 15 Riff-Dateien und 3 Erklärungsdateien.

- [ ] **Schritt 1: Test schreiben** (Tag `[golden]`): Für jeden Fall gleicht `printRiffText (generate (...).riff)` dem Dateiinhalt Zeichen für Zeichen (Zeilenenden auf `\n` normalisiert); die Erklärungsdateien ebenso. Fehlt eine Datei, schlägt der Test mit dem Hinweis auf `riffcli golden --update` fehl.
- [ ] **Schritt 2: Rot prüfen.** **Schritt 3: `riffcli gen` und `riffcli golden` implementieren.**
- [ ] **Schritt 4: Golden-Dateien erzeugen:** `build\Debug\riffcli.exe golden --dir tests\golden --update`.
- [ ] **Schritt 5: Sichtprüfung vor dem Commit.** Jede der 15 Dateien lesen und gegen diese Liste halten: Taktsummen stimmen; Pedal auf der tiefsten Saite, gedämpft; Akkorde auf benachbarten Saiten; kein Bund über dem Niveau des Presets; Thrash zeigt Gallops; Slam zeigt Pausen; Djent wiederholt einen Zyklus von 23 Schritten. Fällt etwas auf, wird es im Phasenbericht genannt und nicht in der Golden-Datei von Hand geändert.
- [ ] **Schritt 6: Grün prüfen** mit `TEST-CORE "[golden]"`.
- [ ] **Schritt 7: Commit.** `git commit -m "Add golden riffs per preset and riffcli gen"`

---

### P4.10 [Sonnet]: Viertes Test-Preset und Preset-Anleitung

Belegt, dass die Engine weitere Genres ohne Codeänderung aufnimmt.

**Files:** Create `tests/fixtures/presets/test-hardcore.json`, `presets/README.md`. Test `tests/core/ExtensibilityTests.cpp`.

Inhalt `test-hardcore.json`: `global.bpm` 175 und `tempoRange` [160, 190] (S-EASLEY2015), `global.feel` Double (P), 6 Saiten Standard (P), `riffTypeWeights.Double`: StraightOpen 700, PedalTone 300 (P), `schemaWeights`: AAPrime 400, AAAB 200, ABB 200, Sequence 200 (P, basis S-EASLEY2015), `pitch.chordId` `power5`, `chordOn` All (P, basis S-EASLEY2015), `pitch.intervalWeights` mit Index 1, 3, 6 auf 1500 (S-EASLEY2015: Grundtonschritte b2, kleine Terz, Tritonus; Zahl P), Zellen `d-beat` `8d 8d 8` (straight; StraightOpen, PedalTone; S-EASLEY2015: 3+3+2) und `eighths` `8 8` (straight; beide Typen; P).

`presets/README.md` (Deutsch, höchstens eine Bildschirmseite): Aufbau einer Preset-Datei, Bedeutung von `value`, `source`, `basis`, `note`, die Kennzeichen `PRAXIS`, `PRAXIS-REF`, `DEF`, Tokens für Zellen, wie man ein eigenes Preset anlegt und in der App neu lädt.

- [ ] **Schritt 1: Test schreiben** (Tag `[extensibility]`): `test-hardcore.json` lädt ohne Fehler; `generate` für Seeds 1..100 in allen drei Modi besteht die Eigenschaften aus P4.1; mindestens 50 % der Riffs enthalten die Zelle `d-beat`; der Test nutzt keine Funktion, die nicht auch die drei Genre-Presets nutzen.
- [ ] **Schritt 2: Rot prüfen.** **Schritt 3: Preset und README schreiben.** **Schritt 4: Grün prüfen** mit `TEST-CORE "[extensibility]"`, danach `TEST-ALL`.
- [ ] **Schritt 5: Commit und Push.** `git commit -m "Add fourth test preset proving data-driven genres, document preset format"`, danach Git-Ablauf Schritt 3.
