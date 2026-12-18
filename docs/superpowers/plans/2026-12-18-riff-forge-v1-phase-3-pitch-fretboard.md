# Phase 3: Tonhöhe und Griffbrett

Teil von `2026-12-18-riff-forge-v1.md`. Dort stehen Global Constraints, Quellen, Kurzbefehle und Git-Ablauf.

**Branch:** `phase-3-pitch-fretboard`
**Ergebnis:** Aus einer Rhythmusschicht entstehen Töne nach Riff-Typ, Intervallsprache und metrischem Gewicht, dazu ein spielbarer Fingersatz, Anschlagsrichtung, Spieltechniken und alle Messwerte.

Gemeinsame Festlegungen:
- Ein „Grad“ ist ein Abstand in Halbtönen über dem Grundton. Der Grundton ist `pitch.rootMidi`, bei -1 die tiefste Leersaite.
- Alle Gewichte sind Promille-Ganzzahlen. Produkte werden in `std::uint64_t` gerechnet und vor `Rng::pick` auf `int` gebracht: Ist die Summe >= 2^31, werden alle Gewichte durch 1024 geteilt; ein Gewicht, das vorher > 0 war, bleibt mindestens 1.
- Erklärungseinträge dieser Phase haben `stage = "pitch"`, `"fretboard"` oder `"technique"`.

---

### P3.1 [Sonnet]: Skalen und Akkordformen

**Files:** Create `core/include/riffcore/Scales.h`, `core/src/Scales.cpp`. Modify `core/src/Params.cpp` (Prüfung der IDs). Test `tests/core/ScalesTests.cpp`.

**Interfaces (Produces):**

```cpp
struct Scale { std::string id; std::string nameDe; std::vector<int> pcs; };
struct ChordShape { std::string id; std::string nameDe; std::vector<int> intervals; };
std::span<const Scale> allScales();          const Scale* findScale (std::string_view id);
std::span<const ChordShape> allChords();     const ChordShape* findChord (std::string_view id);
int resolveRoot (const Params&);             // pitch.rootMidi, or lowest open string when -1
bool inScale (const Scale&, int degree);     // works for negative degrees
```

Tabellen (DEF):

| Skala | Halbtöne | Skala | Halbtöne |
|---|---|---|---|
| `ionian` | 0 2 4 5 7 9 11 | `harmonic-minor` | 0 2 3 5 7 8 11 |
| `dorian` | 0 2 3 5 7 9 10 | `phrygian-dominant` | 0 1 4 5 7 8 10 |
| `phrygian` | 0 1 3 5 7 8 10 | `minor-pentatonic` | 0 3 5 7 10 |
| `lydian` | 0 2 4 6 7 9 11 | `blues` | 0 3 5 6 7 10 |
| `mixolydian` | 0 2 4 5 7 9 10 | `diminished-hw` | 0 1 3 4 6 7 9 10 |
| `aeolian` | 0 2 3 5 7 8 10 | `diminished-wh` | 0 2 3 5 6 8 9 11 |
| `locrian` | 0 1 3 5 6 8 10 | `whole-tone` | 0 2 4 6 8 10 |
| `chromatic` | 0 bis 11 | | |

Akkordformen: `single` {0}, `power5` {0, 7}, `power58` {0, 7, 12}, `power4` {0, 5}, `octave` {0, 12}, `tritone` {0, 6}.

`validate` meldet unbekannte `pitch.scaleId` und `pitch.chordId`; `sanitize` setzt `"aeolian"` bzw. `"power5"`. Dazu: `pitch.rootMidi` ist -1 oder liegt in 12..88 (sonst -1).

- [ ] **Schritt 1: Tests schreiben** (Tag `[scales]`): jede Skala oben mit ihren Halbtönen; jede Akkordform; `findScale ("gibtsnicht") == nullptr`; `inScale (aeolian, -2)` wahr, `inScale (aeolian, -1)` falsch; `resolveRoot` liefert 40 für `Params{}` und 38 bei `rootMidi = 38`; `validate` mit `scaleId = "x"` meldet `pitch.scaleId`.
- [ ] **Schritt 2: Rot prüfen.** **Schritt 3: Implementieren.** **Schritt 4: Grün prüfen** mit `TEST-CORE "[scales],[params]"`.
- [ ] **Schritt 5: Commit.** `git commit -m "Add scale and chord shape tables"`

---

### P3.2 [Opus]: Tonzelle durch gewichteten Intervallgang

**Files:** Create `core/include/riffcore/PitchCell.h`, `core/src/PitchCell.cpp`. Test `tests/core/PitchCellTests.cpp`.

**Interfaces:**
- Consumes: `PitchParams`, `Scale`, `Instrument`, `Rng`.
- Produces:

```cpp
struct PitchCell { std::vector<int> degrees; bool operator== (const PitchCell&) const = default; };
int baseWeight (int degree, const PitchParams&);        // 0 = forbidden
std::vector<int> candidateDegrees (const PitchParams&, int rootMidi, const Instrument&, int maxFret, Explanation&);
PitchCell generatePitchCell (int length, const PitchParams&, std::span<const int> candidates, Rng&, Explanation&);
```

Regeln:
- `baseWeight (s)` = (`inScale` ? 1000 : `outOfScalePermille`) mal `intervalWeights[s mod 12]` durch 1000 (Intervallsprache: die Gewichte je Intervall über dem Grundton setzt das Preset mit Quelle, zum Beispiel b2 und Tritonus für Thrash nach S-WIKI-THRASH).
- `candidateDegrees`: alle s in `ambitusLow..ambitusHigh` mit `baseWeight (s) > 0` und `rootMidi + s` zwischen der tiefsten Leersaite und höchster Leersaite plus `maxFret`, aufsteigend. Ist die Liste leer: `{0}` und Eintrag `pitch.noCandidates`.
- Erster Ton: `pick` über `baseWeight`.
- Jeder weitere Ton s nach `prev` (und `prev2`, falls vorhanden): Gewicht = `baseWeight (s)` mal `stepWeights[min (|s - prev|, 12)]` durch 1000, mal folgende Faktoren:
  - Regression zur Mitte (S-HURON): `mid` = mittleres Element der Kandidatenliste. Bei `|s - mid| < |prev - mid|`: mal `(1000 + regressionPermille)` durch 1000.
  - Umkehr nach Sprung (S-HURON): bei `|prev - prev2| >= skipThreshold` und Richtung von `prev` nach s entgegengesetzt zur Richtung von `prev2` nach `prev`: mal `(1000 + postSkipReversalPermille)` durch 1000.
  - Kontur (`PRAXIS`): `Ascending`: bei `s < prev` mal 250 durch 1000. `Descending`: bei `s > prev` mal 250 durch 1000. `Arch`: erste Hälfte wie `Ascending`, zweite wie `Descending`. `Free`: kein Faktor.
- Sind alle Gewichte 0: s = `prev`.
- Ein Eintrag `pitch.cell` mit `args["degrees"]` (Komma-getrennt) und Quelle S-HURON.

- [ ] **Schritt 1: Tests schreiben** (Tag `[pcell]`), Instrument Standard 6, Grundton 40, `maxFret` 15, Länge 4, Seeds 1..200: jeder Grad ist ein Kandidat; bei `scaleId = "aeolian"` und `outOfScalePermille = 0` liegen alle Grade in der Skala; bei `scaleId = "chromatic"` und `intervalWeights` nur an 0, 1 und 6 größer 0 kommen nur Grade mit Rest 0, 1, 6 vor; bei `stepWeights` nur an Index 1 größer 0 ist jeder Schritt genau ein Halbton; bei `Contour::Ascending` und `stepWeights[0] = 0` sind über 200 Zellen der Länge 8 mindestens 65 % aller Schritte aufwärts; der Anteil der Richtungsumkehrungen nach Sprüngen ist mit `postSkipReversalPermille = 1000` höher als mit 0 (je 2000 Zellen der Länge 8); `ambitusHigh = 36` auf 6 Saiten mit `maxFret = 5` liefert keinen Kandidaten über Grad 29; `intervalWeights` nur an Index 1 größer 0 und `ambitusLow = 0`, `ambitusHigh = 0` liefert `{0}` und `pitch.noCandidates`; gleicher Seed ergibt dieselbe Zelle.
- [ ] **Schritt 2: Rot prüfen.** **Schritt 3: Implementieren.** **Schritt 4: Grün prüfen** mit `TEST-CORE "[pcell]"`.
- [ ] **Schritt 5: Commit.** `git commit -m "Add pitch cell generation by weighted interval walk"`

---

### P3.3 [Opus]: Benannte Tonhöhen-Operatoren

**Files:** Modify `core/include/riffcore/Ops.h`, `core/src/Ops.cpp`. Test `tests/core/PitchOpsTests.cpp`.

**Interfaces:**
- Consumes: `Op`, `OpId`, `PitchCell`.
- Produces: `PitchCell applyPitchOp (const PitchCell&, Op, std::span<const int> candidates);` und `inverseOf` für die Tonhöhen-Operatoren.

Definitionen (Motivoperatoren nach Research Abschnitt 3). „Einrasten“ heißt: Ein Grad, der kein Kandidat ist, wird durch den nächstgelegenen Kandidaten ersetzt, bei Gleichstand durch den tieferen.

| OpId | `a` | Wirkung | Umkehrung |
|---|---|---|---|
| `PiSequence` | Halbtöne | jeder Grad plus `a`, dann einrasten | `PiSequence (-a)` |
| `PiInvert` | Achse (Grad) | `2a - s`, dann einrasten | `PiInvert (a)` |
| `PiRetrograde` | ungenutzt | Reihenfolge umkehren | `PiRetrograde` |
| `PiAugment` | ungenutzt | jeder Ton zweimal, auf die alte Länge gekürzt | keine |
| `PiFragment` | Anzahl >= 1 | die ersten `a` Töne wiederholt bis zur alten Länge | keine |

- [ ] **Schritt 1: Tests schreiben** (Tag `[pops]`), Zelle Z = {0, 3, 5, 7}, Kandidaten K = 0..12: `PiSequence 2` = {2, 5, 7, 9}; `PiInvert 3` = {6, 3, 1, 0}; `PiRetrograde` = {7, 5, 3, 0}; `PiAugment` = {0, 0, 3, 3}; `PiFragment 2` = {0, 3, 0, 3}; `PiRetrograde` zweimal = Z; `PiSequence 2` dann `PiSequence -2` = Z; mit Kandidaten {0, 2, 3, 5, 7, 8, 10, 12}: `PiSequence 1` = {0, 3, 5, 8}; jedes Ergebnis hat die Länge der Eingabe und nur Kandidaten; `inverseOf ({PiInvert, 3}) == Op {PiInvert, 3}`; `inverseOf ({PiFragment, 2})` ist `nullopt`.
- [ ] **Schritt 2: Rot prüfen.** **Schritt 3: Implementieren.** **Schritt 4: Grün prüfen** mit `TEST-CORE "[pops]"`.
- [ ] **Schritt 5: Commit.** `git commit -m "Add named pitch operators"`

---

### P3.4 [Opus]: Rollen und Tonzuweisung (Kern der Kopplung Rhythmus -> Töne)

**Files:** Create `core/include/riffcore/PitchAssign.h`, `core/src/PitchAssign.cpp`. Test `tests/core/PitchAssignTests.cpp`.

**Interfaces:**
- Consumes: `RhythmLayer`, `SlotPlan`, `weightAt`, `generatePitchCell`, `applyPitchOp`, `findChord`, `resolveRoot`, `SeedSet`.
- Produces:

```cpp
struct PitchSlot { Role role = Role::Pedal; int degree = 0; int rootOffset = 0; bool chord = false;
                   bool operator== (const PitchSlot&) const = default; };
struct PitchLayer { std::vector<PitchSlot> perOnset; };
PitchLayer assignPitches (const RhythmLayer&, std::span<const Bar>, const Params&, const SeedSet&, Explanation&);
std::vector<Event> realizeEvents (const RhythmLayer&, const PitchLayer*, const Params&, Explanation&);   // nullptr: events without notes
```

Regeln für `assignPitches`. Grundsatz aus Research Abschnitt 7: Das metrische Gewicht steuert die Tonwahl; auf starken Positionen stehen Pedal oder Grundton, auf schwachen die Spannungstöne. `strongBeatStabilityPermille` regelt die Stärke (500 = neutral, darunter umgekehrt). Alle Zahlen in den Formeln sind `PRAXIS`.

1. **Zellen je Label.** Zelle A aus `substream (seeds.pitch, Stage::PitchCell, 0)` mit Länge `pitch.cellLength`. Für Label B wird aus `substream (seeds.pitch, Stage::PitchOps, 0)` gezogen: Bei `chance (500)` und nicht leerem `allowedOps` ist B ein Operator auf A (`id = allowedOps[below (Anzahl)]`; `a`: Sequence = `sequencePlan[1 mod Größe]`, bei 0 dann 2; Invert = erster Grad von A; Fragment = `range (1, max (1, Länge / 2))`), Eintrag `pitch.op`. Sonst eine neue Zelle aus `Stage::PitchCell`, Index 1.
2. **Slot-Abwandlungen.** `transpose != 0` (Schema Sequence, S-EASLEY2015): `PiSequence (transpose)` auf die Zelle des Slots. `varied` (A'): Für Anschläge im Schwanz des Slots (wie in P2.9) gilt ein Operator auf der Zelle, gezogen wie bei Label B aus `Stage::PitchOps`, Index 1. `callResponse` (Begriff S-WIKI-FUNK, Regel `PRAXIS`): In der zweiten Hälfte jedes Slots gilt `PiInvert` um den ersten Grad; der letzte Anschlag des Slots mit Rolle Break oder Chord erhält Grad 0; Eintrag `pitch.callResponse`.
3. **Rollen je Riff-Typ des Slots** (S-GARZA2021 für die Typen). `rng` = `substream (seeds.pitch, Stage::PitchAssign, Slotindex)`. „Nächster Zellton“ läuft je Slot zyklisch durch die Zelle.
   - **PedalTone:** n Anschläge. Zahl der Ausbruchstöne `B = gerundet n * (1000 - pedalPermille) / 1000`, mindestens 1 bei `pedalPermille < 1000` und n >= 2. Punktzahl je Anschlag, in Zeitreihenfolge berechnet: 400 bei Accent, plus 200 bei Dauer >= doppelter Median der Slot-Dauern, plus `(-Gewicht) * (strongBeatStabilityPermille - 500) / 5`, plus `rng.below (100)`. Bei `strongBeatStabilityPermille >= 500` ist ein Anschlag auf einem Taktanfang immer Pedal. Die B höchsten Punktzahlen (Gleichstand: früherer Anschlag) werden Break und erhalten in Zeitreihenfolge den nächsten Zellton. Alle anderen: Pedal, Grad 0.
   - **Tremolo:** alle Break. Grad = `Zelle[k mod Länge]` mit `k = (onset - Slotanfang) / holdTicks`. Bei `strongBeatStabilityPermille >= 500` hat der Abschnitt `k = 0` Grad 0 und Rolle Root.
   - **Breakdown:** alle Root mit Grad 0. Ein Anschlag mit Accent wird mit `rng.chance (1000 - pedalPermille)` zu Break mit dem nächsten Zellton. Der letzte Anschlag des letzten Slots erhält `chord = true`.
   - **StraightOpen, WeakBeatSyncopation:** alle Chord. Grad = `Zelle[k mod Länge]` mit k wie bei Tremolo; bei `strongBeatStabilityPermille >= 500` hat `k = 0` Grad 0.
   - **LongDurations:** alle Chord, je Anschlag der nächste Zellton; der erste des Slots hat bei `strongBeatStabilityPermille >= 500` Grad 0.
4. **Grundtonplan.** `rootOffset = rootPlan[Taktindex mod Größe]`.
5. **Akkord.** `chordOn`: `None` nie; `All` immer; `Breaks` bei Rolle Break oder Chord; `Accents` bei Accent. Ein in Regel 3 gesetztes `chord = true` bleibt außer bei `None`.
6. **Polymeter** (S-LUCAS2018: Tonhöhen- und Rhythmuszyklus getrennt): Regeln 1–5 gelten für die Anschläge der ersten Zykluskopie. Bei `pitchCycleLength = P > 0` gilt `perOnset[i] = perOnset[i mod P]` über das ganze Riff, wobei die ersten P Einträge aus den ersten P Anschlägen stammen. Bei `P == 0` wiederholt jede Zykluskopie die Einträge der ersten; überzählige Anschläge einer abgeschnittenen Kopie nutzen die Einträge am gleichen Index.
7. Einträge: `pitch.roles` je Slot mit `breaks`, `pedal`, `type`; Quelle S-GARZA2021.

Regeln für `realizeEvents`: Je Anschlag ein Ereignis mit `onset`, `duration`, `artic`, `slot`, `role`. Ohne `PitchLayer`: keine Noten, `role = Unassigned`. Sonst: Rolle Pedal mit `pedalOpen`: eine Note mit `midi = instrument.openMidi[pedalString]` (Eintrag `pitch.pedal.openString`, einmal je Riff). Sonst `midi = Grundton + rootOffset + degree`; bei `chord` zusätzlich die Intervalle von `chordId`. Töne über der höchsten Leersaite plus `playability.maxFret` entfallen, der tiefste bleibt. `string` und `fret` bleiben -1.

- [ ] **Schritt 1: Tests schreiben** (Tag `[passign]`), Rhythmusschichten von Hand gebaut (16 Sechzehntel, 4/4, ein Slot), sofern nicht anders genannt: PedalTone mit `pedalPermille = 750`: genau 4 Break, 12 Pedal; `pedalPermille = 1000`: alle Pedal; `pedalPermille = 0`: nur der Taktanfang ist Pedal; mit Accent auf Anschlag 5 und `strongBeatStabilityPermille = 500` ist Anschlag 5 Break; bei 1000 ist über Seeds 1..100 das mittlere Gewicht der Break-Positionen kleiner als das der Pedal-Positionen, bei 0 größer; Tremolo mit `holdTicks = 960`: je Viertel ein konstanter Grad, erstes Viertel Grad 0; Breakdown ohne Akzente: alle Grad 0, letzter Anschlag `chord`; StraightOpen mit `power5`: jedes Ereignis nach `realizeEvents` hat zwei Noten im Abstand 7; `rootPlan = {0, 3}` über zwei Takte: Nicht-Pedal-Töne im zweiten Takt um 3 höher bei gleichem Grad; Schema Sequence mit `sequencePlan = {0, 2}`: Grade des zweiten Slots = Grade des ersten plus 2 (chromatische Kandidaten); Polymeter mit `pitchCycleLength = 5`: `perOnset[i] == perOnset[i + 5]` für alle i; `realizeEvents` mit `nullptr`: alle Ereignisse ohne Noten; alle `midi` liegen im Instrument; gleiche Seeds ergeben dieselbe Schicht; anderes `seeds.pitch` ändert die Schicht, die übergebene Rhythmusschicht bleibt unverändert; ein anderes `seeds.rhythm` bei gleichem `seeds.pitch` und gleicher Rhythmusschicht ändert die Tonschicht nicht.
- [ ] **Schritt 2: Rot prüfen.** **Schritt 3: Implementieren.** **Schritt 4: Grün prüfen** mit `TEST-CORE "[passign]"`.
- [ ] **Schritt 5: Commit.** `git commit -m "Add role assignment and pitch realisation driven by metric weight"`

---

### P3.5 [Opus]: Griffbrett-Solver

**Files:** Create `core/include/riffcore/Fretboard.h`, `core/src/Fretboard.cpp`. Test `tests/core/FretboardTests.cpp`.

**Interfaces:**
- Consumes: `Event`, `Instrument`, `PlayabilityParams`, `PitchParams`, `TechniqueParams`.
- Produces:

```cpp
struct SolverWeights { int shiftPerFret = 10; int spanPerFret = 4; int stringSkip = 3; int positionPerFret = 1;
                       int openPedalBonus = 6; int splitChord = 8; int preferredPositionPerFret = 2; };   // all PRAXIS
struct SolveResult { int cost = 0; int foldedNotes = 0; int reducedChords = 0; };
SolveResult solveFretboard (std::vector<Event>&, const Instrument&, const PlayabilityParams&, const PitchParams&,
                            const TechniqueParams&, std::span<const std::uint8_t> frozen, Explanation&,
                            const SolverWeights& = {});
int fingeringCost (std::span<const Event>, const PitchParams&, const SolverWeights& = {});
```

Verfahren (S-TABSOLVER: Fingersatz als billigster Pfad durch die Kandidaten je Ereignis; alle Gewichte `PRAXIS`):
- **Kandidaten** eines Ereignisses: Zuordnungen der nach Tonhöhe sortierten Noten auf streng aufsteigende Saiten mit `fret = midi - openMidi[string]` in `0..min (instrument.frets, maxFret)`. Bund 0 nur bei `technique.openStrings`. Spannweite (höchster minus tiefster gegriffener Bund) <= `maxSpan`. Lage des Kandidaten = tiefster gegriffener Bund, -1 wenn nur Leersaiten. Aufzählung in fester Reihenfolge: Saiten lexikografisch aufsteigend.
- **Knotenkosten:** `spanPerFret` mal Spannweite, plus `positionPerFret` mal Lage (bei Lage >= 0), plus `splitChord` mal Zahl übersprungener Saiten im Akkord, minus `openPedalBonus` bei Rolle Pedal auf der Leersaite `pedalString`, plus `preferredPositionPerFret` mal `|Lage - positionFret|` bei `positionFret >= 0` und Lage >= 0.
- **Übergangskosten:** `shiftPerFret` mal `|Lage_neu - getragene Lage|`, wenn beide >= 0; plus `stringSkip` mal `max (0, |tiefste Saite neu - tiefste Saite alt| - 1)`. Die getragene Lage ist die Lage des letzten Ereignisses mit gegriffenem Ton.
- **Suche:** dynamische Programmierung über Zustände (Kandidat, getragene Lage). Bei gleichen Kosten gewinnt der Kandidat mit dem kleineren Index. Ereignisse ohne Noten werden übersprungen. Ereignisse mit `frozen[i] != 0` haben genau den Kandidaten aus ihren vorhandenen `string`/`fret`-Werten.
- **Kein Kandidat:** (1) War nur das Leersaiten-Verbot schuld, wird Bund 0 für dieses Ereignis erlaubt (`fretboard.openForced`). (2) Töne unter der tiefsten Leersaite steigen oktavweise, Töne über dem höchsten spielbaren Ton fallen oktavweise (`fretboard.octaveFold`, zählt in `foldedNotes`). (3) Lässt sich ein Akkord nicht greifen, entfällt jeweils sein höchster Ton, bis ein Kandidat existiert (`fretboard.chordReduced`). Danach hat jedes Ereignis mit Noten einen Griff.
- Ergebnis: `string` und `fret` jeder Note gesetzt, `midi` bei Faltung angepasst. Eintrag `fretboard.solved` mit `cost`. Töne mit `Tap` zählen nicht zur Spannweite.

- [ ] **Schritt 1: Tests schreiben** (Tag `[fretboard]`), Standard 6 Saiten, `maxSpan` 4, `maxFret` 15, sofern nicht anders genannt: Pedal `midi` 40 liegt auf Saite 0, Bund 0; Powerchord {47, 54} nach einem Pedal liegt auf Saite 1 Bund 2 und Saite 2 Bund 4; 8 Saiten, Pedal 30: Saite 0, Bund 0; 8 Saiten, Ton 28: nach dem Lösen `midi == 40` und `foldedNotes == 1` (Review Focus 3); Ton 100 auf 6 Saiten wird nach unten gefaltet und ist spielbar; Akkord {45, 46} mit `maxSpan = 2` wird auf einen Ton reduziert, `reducedChords == 1`; Stimmung `C2 G2 C3 F3 A3 D4`, Akkord {36, 43}: Saiten 0 und 1, Bund 0 und 0; `openStrings = false` und Ton 45: Saite 0, Bund 5; `openStrings = false` und Ton 40: Bund 0 mit `fretboard.openForced`; ein eingefrorenes Ereignis behält Saite und Bund; `positionFret = 7` legt den Ton 52 auf Saite 1, Bund 7 statt auf Saite 2, Bund 2; für 200 Zufallsfolgen aus `realizeEvents` (verschiedene Typen und Seeds): jede Note hat `midi == openMidi[string] + fret`, Bund <= `maxFret`, Spannweite je Ereignis <= `maxSpan`, keine Saite doppelt, `checkInvariants` leer; zweimal lösen ergibt dasselbe; `fingeringCost` des Ergebnisses ist `SolveResult::cost`.
- [ ] **Schritt 2: Rot prüfen.** **Schritt 3: Implementieren.** **Schritt 4: Grün prüfen** mit `TEST-CORE "[fretboard]"`.
- [ ] **Schritt 5: Commit.** `git commit -m "Add fretboard solver for 6 to 8 strings and free tunings"`

---

### P3.6 [Opus]: Anschlagsmodell und Spielbarkeitsbericht

**Files:** Create `core/include/riffcore/Playability.h`, `core/src/Playability.cpp`. Test `tests/core/PlayabilityTests.cpp`.

**Interfaces:**
- Consumes: `Event`, `Riff`, `fingeringCost`, `PlayabilityParams`, `TechniqueParams`.
- Produces:

```cpp
Tick minIoiTicks (int bpm, int npsX10);                  // ceil (kPpq * bpm * 10 / (60 * npsX10)), integer arithmetic
PlayabilityParams playabilityDefaults (SkillLevel);      // Custom returns the Intermediate values with level = Custom
void assignPicking (std::vector<Event>&, int bpm, const TechniqueParams&, const PlayabilityParams&);
enum class ViolationKind { Span, MaxFret, DownpickSpeed, AlternateSpeed, Unsolved, ShiftsPerBar };
struct Violation { ViolationKind kind; int bar = 0; int eventIndex = 0; };
struct PlayabilityReport { int cost = 0; int noteEvents = 0; int maxSpan = 0; int maxFret = 0; int maxShiftsInBar = 0;
                           int peakNpsX10 = 0; std::vector<Violation> violations;
                           bool playable() const;          // no violation other than ShiftsPerBar
                           double costPerNote() const; };  // cost / max (1, noteEvents)
PlayabilityReport analyzePlayability (const Riff&, const Params&);
```

Festlegungen (alle Zahlen `PRAXIS`; Downpicking als Stilmerkmal S-WIKI-THRASH):

| Niveau | `maxSpan` | `maxFret` | `maxShiftsPerBar` | `maxDownpickNpsX10` | `maxAlternateNpsX10` |
|---|---|---|---|---|---|
| Beginner | 3 | 12 | 1 | 50 | 80 |
| Intermediate | 4 | 15 | 2 | 60 | 120 |
| Advanced | 5 | 24 | 4 | 73 | 160 |

- Der Generator nutzt `minIoiTicks (bpm, maxAlternateNpsX10)` als `minIoi` der Rhythmusstufe, bei `picking == Down` `minIoiTicks (bpm, maxDownpickNpsX10)` (P4.1). So entsteht kein Riff über der Anschlagsgrenze.
- `assignPicking`: Ereignisse mit HammerOn, PullOff, Tap oder ohne Anschlag (SlideIn) erhalten `Stroke::None` und zählen nicht. `downTicks = minIoiTicks (bpm, maxDownpickNpsX10)`.
  - `Down`: alle Down.
  - `Alternate`: abwechselnd Down, Up; nach einer Lücke oder einem Abstand >= `kPpq` beginnt es wieder mit Down.
  - `Auto`: Ein Lauf ist eine längste Folge aufeinanderfolgender Anschläge mit Abständen < `downTicks`. Außerhalb von Läufen Down. Im Lauf abwechselnd, beginnend mit Down beim ersten Anschlag des Laufs.
- `analyzePlayability`: `Span` bei Spannweite > `maxSpan`; `MaxFret` bei Bund > `maxFret`; `Unsolved` bei Note ohne Saite; `DownpickSpeed`, wenn zwei aufeinanderfolgende Down-Anschläge näher als `downTicks` liegen; `AlternateSpeed`, wenn zwei Anschläge näher als `minIoiTicks (bpm, maxAlternateNpsX10)` liegen; `ShiftsPerBar`, wenn die Zahl der Lagenwechsel in einem Takt `maxShiftsPerBar` übersteigt (Warnung, macht das Riff nicht unspielbar). `peakNpsX10` aus dem kleinsten Anschlagsabstand.

- [ ] **Schritt 1: Tests schreiben** (Tag `[playability]`): `minIoiTicks (180, 120) == 240`; `minIoiTicks (200, 120) == 267`; `minIoiTicks (300, 80) == 600`; `playabilityDefaults` je Niveau mit den Tabellenwerten; Gallop `8 16 16` viermal bei 180 BPM, `Auto`, Advanced: Anschläge D D U D D U D D U D D U; Achtel bei 180 BPM, Intermediate (`downTicks` 480): alle Down; Achtel bei 200 BPM, Intermediate: abwechselnd; `Down` mit Sechzehnteln bei 180 BPM meldet `DownpickSpeed`; ein Ereignis mit HammerOn hat `Stroke::None`; ein Riff mit Griff über 5 Bünde bei `maxSpan = 4` meldet `Span` und `playable() == false`; drei Lagenwechsel in einem Takt bei `maxShiftsPerBar = 2` melden `ShiftsPerBar` und `playable() == true`; `costPerNote` eines leeren Riffs ist 0.
- [ ] **Schritt 2: Rot prüfen.** **Schritt 3: Implementieren.** **Schritt 4: Grün prüfen** mit `TEST-CORE "[playability]"`.
- [ ] **Schritt 5: Commit.** `git commit -m "Add picking model, skill levels and playability report"`

---

### P3.7 [Sonnet]: Spieltechniken

**Files:** Create `core/include/riffcore/Technique.h`, `core/src/Technique.cpp`. Test `tests/core/TechniqueTests.cpp`.

**Interfaces:**
- Consumes: gelöste `Event`-Liste, `TechniqueParams`, `Rng`.
- Produces: `void decorateTechnique (std::vector<Event>&, const TechniqueParams&, Rng&, Explanation&);`

Die Research nennt für diese Techniken keine genrespezifischen Quellen. Alle Regeln und Wahrscheinlichkeiten sind `PRAXIS`, die Defaults sind 0. Verarbeitung in Zeitreihenfolge; je Ereignis werden die Regeln in dieser Reihenfolge geprüft und nur für zutreffende Regeln wird gezogen. Ein Ereignis erhält höchstens eines von SlideIn, HammerOn/PullOff, Bend, Pinch, Tap.

| Technik | Bedingung | Wahrscheinlichkeit | Wirkung |
|---|---|---|---|
| Slide | Einzelton, Vorgänger Einzelton auf derselben Saite, beide gegriffen, Bundabstand 1..5, Abstand der Anschläge >= 480 | `slidePermille` | `SlideIn` |
| Legato | Einzelton, Vorgänger Einzelton auf derselben Saite, anderer Bund, Bundabstand <= 4, Abstand <= 480, beide ohne PalmMute | `legatoPermille` | `HammerOn` bei höherem, `PullOff` bei tieferem Bund |
| Bend | Rolle Break, Einzelton, Bund >= 3, Dauer >= 960 | `bendPermille` | `Bend` (ein Halbton) |
| Pinch | Rolle Break, Einzelton, gegriffen, Accent, ohne PalmMute, Dauer >= 480 | `pinchPermille` | `Pinch` |
| Dead | Rolle Pedal mit PalmMute | `deadPermille` | `Dead` |
| Tap | Einzelton mit HammerOn oder PullOff aus dieser Runde, Bund >= 12 | `tapPermille` | `Tap` statt HammerOn/PullOff |

Je gesetzter Technik ein Eintrag `technique.<name>` mit Taktnummer.

Hinweis zur Reihenfolge in der Pipeline (P4.1): `applyArticulation` setzt PalmMute vor `decorateTechnique`.

- [ ] **Schritt 1: Tests schreiben** (Tag `[technique]`): alle Wahrscheinlichkeiten 0 lassen die Ereignisse unverändert und ziehen keinen Zufallswert (ein danach gezogener Wert ist derselbe wie ohne Aufruf); je Technik ein passender Fall mit 1000, der genau das Kennzeichen setzt, und ein knapp unpassender Fall (zum Beispiel Bundabstand 6 beim Slide, PalmMute beim Legato, Bund 2 beim Bend), der es nicht setzt; kein Ereignis trägt zwei der sich ausschließenden Kennzeichen (alle 1000, 100 gelöste Zufallsriffs); gleicher Seed ergibt dasselbe Ergebnis.
- [ ] **Schritt 2: Rot prüfen.** **Schritt 3: Implementieren.** **Schritt 4: Grün prüfen** mit `TEST-CORE "[technique]"`.
- [ ] **Schritt 5: Commit.** `git commit -m "Add rule-based technique decoration"`

---

### P3.8 [Sonnet]: Messwerte gegen Zielbereiche

**Files:** Modify `core/include/riffcore/Metrics.h`. Create `core/src/Metrics.cpp`. Test `tests/core/MetricsTests.cpp`.

**Interfaces:**
- Consumes: `Riff`, `PatternSpan`, die Funktionen aus P2.2, `analysisGrid`, `gridFitsMeter`, `PlayabilityReport`, `Range`, `MetricTargets`.
- Produces:

```cpp
struct Metrics { double lhlPerBar = 0, wnbd = 0, ioiEntropy = 0, pitchClassEntropy = 0, grooveConsistency = 1,
                 playabilityCostPerNote = 0; };
PatternSpan patternOf (const Riff&);
double pitchClassEntropy (const Riff&);
Metrics computeMetrics (const Riff&, const Params&, const PlayabilityReport&);
enum class Verdict { NoTarget, Below, Within, Above };
Verdict judge (double value, const Range&);
struct MetricRow { std::string id; double value; Range target; Verdict verdict; };
std::vector<MetricRow> metricRows (const Metrics&, const MetricTargets&);   // fixed order: lhlPerBar, wnbd, ioiEntropy,
                                                                            // pitchClassEntropy, grooveConsistency, playabilityCostPerNote
```

Festlegungen: Tonklassen-Entropie (S-MUSPY): Shannon-Entropie zur Basis 2 der Häufigkeiten der Tonklassen aller Noten; jede Note eines Akkords zählt; ohne Noten 0. Das Raster für LHL und Groove-Konsistenz ist `analysisGrid` aus allen Anschlägen, Dauern und dem Schlag; passt es zu einer Taktart nicht (`gridFitsMeter` falsch), gilt `rhythm.grid`. `judge`: ohne `set` `NoTarget`; Grenzen zählen als `Within`.

- [ ] **Schritt 1: Tests schreiben** (Tag `[metrics]`): Riff mit nur einer Tonklasse: Entropie 0; zwei Tonklassen gleich oft: 1,0; Powerchords E5 und B5 gleich oft (Tonklassen E, H, F# im Verhältnis 1:2:1): 1,5; Riff ohne Noten: 0; `patternOf` eines RiffText-Gallops hat 12 Anschläge; `computeMetrics` des Gallop-Takts: `ioiEntropy` 0,9183, `lhlPerBar` 0; `judge (2.0, {1.0, 2.0, "PRAXIS-REF", true})` ist `Within`, 2,01 ist `Above`, ohne `set` `NoTarget`; `metricRows` hat 6 Zeilen in der festen Reihenfolge.
- [ ] **Schritt 2: Rot prüfen.** **Schritt 3: Implementieren.** **Schritt 4: Grün prüfen** mit `TEST-CORE "[metrics]"`, danach `TEST-ALL`.
- [ ] **Schritt 5: Commit und Push.** `git commit -m "Add riff metrics and target range verdicts"`, danach Git-Ablauf Schritt 3.
