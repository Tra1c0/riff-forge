# Phase 2: Rhythmus

Teil von `2026-12-18-riff-forge-v1.md`. Dort stehen Global Constraints, Quellen, Kurzbefehle und Git-Ablauf.

**Branch:** `phase-2-rhythm`
**Ergebnis:** `buildRhythmLayer` erzeugt aus Parametern, Preset und Seed die vollständige Rhythmusschicht eines Riffs: Form, Riff-Typ, Zellen, benannte Transformationen, Akzente, Polymeter. Dazu die Rhythmus-Messwerte.

Gemeinsame Festlegungen dieser Phase:
- Alle Positionen und Dauern sind Vielfache des Rasters `grid`, außer eine Zelle bringt ein feineres eigenes Raster mit (Triolenzelle). Für Messwerte gilt dann `analysisGrid`.
- `minIoi` ist der kleinste erlaubte Abstand zweier Anschläge in Ticks. Er kommt ab Phase 4 aus `minIoiTicks` (P3.6); in dieser Phase ist er ein Argument.
- Reihenfolge der Zufallszüge ist Teil der Spezifikation. Wo ein Algorithmus Schritte nummeriert, wird in genau dieser Reihenfolge gezogen.
- Jeder Schritt, der etwas entscheidet, schreibt einen `ExplainEntry` mit `stage = "rhythm"` (bzw. `"form"`), der genannten `ruleId` und dem Quellenkürzel.

Test-Preset für diese Phase, anzulegen in P2.4: `tests/fixtures/presets/rhythm-test.json` mit den Zellen `eighths` (`8 8`, straight, alle Typen), `gallop` (`8 16 16`, gallop, PedalTone, S-PG-THRASH), `revgallop` (`16 16 8`, gallop, PedalTone, S-PG-THRASH), `sixteenths` (`16 16 16 16`, tremolo, Tremolo und PedalTone), `quarter` (`4`, long, alle Typen), `half` (`2`, long, LongDurations), `chug-rest` (`8 r8 8> 8`, break, Breakdown), `triplet` (`8t 8t 8t`, straight, PedalTone); Riff-Typ-Gewichte für `Normal` und `Half`; alle Schemata mit Gewicht 250. Hilfsfunktion `tests/support/TestPresets.h`: `riff::Preset loadFixturePreset (std::string_view fileName);` und `riff::SourceRegistry loadTestSources();`.

---

### P2.1 [Opus]: Metrische Gewichte

**Files:** Create `core/include/riffcore/MetricWeights.h`, `core/src/MetricWeights.cpp`. Test `tests/core/MetricWeightsTests.cpp`.

**Interfaces:**
- Consumes: `Meter`, `Bar`, `Tick`.
- Produces:

```cpp
bool gridFitsMeter (const Meter&, Tick grid);                       // beatTicks % grid == 0 and steps per beat in {1,2,3,4,6,8,12,24}
std::vector<int> metricWeights (const Meter&, Tick grid);           // one value per grid step of the bar; empty if !gridFitsMeter
int weightAt (std::span<const Bar> bars, std::span<const int> grouping, Tick grid, Tick absoluteTick);   // tick wraps at riff length
int beatLevelWeight();                                              // returns -2
Tick analysisGrid (std::span<const Tick> ticks, Tick beatTicks);    // gcd of all values and beatTicks
```

Regel (S-LHL für die Hierarchie; Gruppierung ungerader Takte `PRAXIS`): Das Gewicht ist die negative Tiefe der gröbsten Ebene, auf der die Position liegt. Ebene 0: Taktanfang. Ebene 1: Anfang jeder Gruppe aus `Meter::grouping`. Ebene 2: jeder Schlag (Nennereinheit). Ab Ebene 3: Unterteilung des Schlags. Die Zahl der Rasterschritte je Schlag wird in Primfaktoren zerlegt, Zweien zuerst, dann Dreien; jeder Faktor ist eine weitere Ebene. `grouping` gilt für jede Taktart, zu der die Summe passt, sonst der Default aus P1.2.

- [ ] **Schritt 1: Tests schreiben** (Tag `[weights]`)

```cpp
TEST_CASE ("4/4 on a sixteenth grid has the standard LHL weights", "[weights]")
{
    const auto w = riff::metricWeights (riff::makeMeter ({ 4, 4 }), 240);
    REQUIRE (w == std::vector<int> { 0,-4,-3,-4,-2,-4,-3,-4,-1,-4,-3,-4,-2,-4,-3,-4 });
}
```

  Weitere Fälle mit festen Erwartungen: 4/4, Raster 480: `{0,-3,-2,-3,-1,-3,-2,-3}`. 7/8 mit Gruppen {2,2,3}, Raster 240: `{0,-3,-2,-3,-1,-3,-2,-3,-1,-3,-2,-3,-2,-3}`. 3/4, Raster 480: `{0,-3,-2,-3,-2,-3}`. 4/4, Raster 320: `{0,-3,-3,-2,-3,-3,-1,-3,-3,-2,-3,-3}`. 4/4, Raster 160, erster Schlag: `{0,-4,-4,-3,-4,-4}`. 7/8 mit Raster 320: leer und `gridFitsMeter` falsch. `weightAt` über zwei Takte 4/4 + 7/8 an Tick 3840 ist 0 und an Tick 3840 + 960 ist -1. `analysisGrid ({240, 160}, 960) == 80`.

- [ ] **Schritt 2: Rot prüfen.** **Schritt 3: Implementieren.** **Schritt 4: Grün prüfen** mit `TEST-CORE "[weights]"`.
- [ ] **Schritt 5: Commit.** `git commit -m "Add metric weight hierarchy for arbitrary meters and grids"`

---

### P2.2 [Sonnet]: Rhythmus-Messwerte

**Files:** Create `core/include/riffcore/Pattern.h`, `core/include/riffcore/RhythmMetrics.h`, `core/src/RhythmMetrics.cpp`. Test `tests/core/RhythmMetricsTests.cpp`.

**Interfaces:**
- Consumes: `metricWeights`, `weightAt`.
- Produces:

```cpp
// Pattern.h
struct Onset { Tick onset = 0; Tick duration = 0; std::uint16_t artic = 0; std::string cellId;
               bool operator== (const Onset&) const = default; };
struct PatternSpan { std::vector<Onset> onsets; Tick length = 0; bool operator== (const PatternSpan&) const = default; };
PatternSpan patternFromSteps (std::string_view steps, Tick grid);   // "x..x..x." ; duration = distance to next onset or end

// RhythmMetrics.h
struct MetricContext { std::span<const Bar> bars; std::span<const int> grouping; Tick grid; };
int    lhlSyncopation (const PatternSpan&, const MetricContext&);
double lhlPerBar (const PatternSpan&, const MetricContext&);         // lhlSyncopation / bar count
double wnbd (const PatternSpan&, const MetricContext&);
double ioiEntropy (const PatternSpan&);                              // bits
double grooveConsistency (const PatternSpan&, const MetricContext&);
```

Definitionen. Das Riff wird als Schleife gelesen: nach dem letzten Anschlag folgt wieder der erste.
- **LHL-Synkopierung (S-LHL):** Nach Fitch & Rosenfeld 2007, Anhang (Prüfschritt P2.2): Jede Pause R, der ein klingender Anschlag N mit kleinerem Gewicht vorausgeht, zählt `w(R) - w(N)`. Eine metrische Einheit, die nur aus Pausen besteht, zählt als eine Pause an ihrem Anfang (Einheit = von R bis zur nächsten Position mit Gewicht >= `w(R)`). Summe über alle Pausen. (Ursprünglich: nur die stärkste Pause je Anschlag; die Tests oben ergeben in beiden Fassungen dasselbe.)
- **WNBD (S-WNBD2005):** Schläge sind die Nennereinheiten jedes Takts. Für jeden Anschlag x zwischen den Schlägen `e_i <= x < e_(i+1)`: `T(x)` ist der kleinere Abstand zu `e_i` oder `e_(i+1)` in Schlägen. Die Note endet am nächsten Anschlag. `D(x) = 0`, wenn x auf einem Schlag liegt; `1/T(x)`, wenn die Note spätestens bei `e_(i+1)` endet; `2/T(x)`, wenn sie nach `e_(i+1)` und spätestens bei `e_(i+2)` endet; `1/T(x)`, wenn sie nach `e_(i+2)` endet. WNBD ist der Mittelwert von `D`.
- **IOI-Entropie:** Shannon-Entropie zur Basis 2 der Häufigkeiten der Abstände aufeinanderfolgender Anschläge.
- **Groove-Konsistenz (S-MUSPY):** Je Takt ein Vektor „Anschlag ja/nein“ je Rasterschritt. Wert = 1 minus Mittel über benachbarte, gleich lange Takte von (Zahl abweichender Positionen / Zahl der Positionen). Ohne vergleichbares Paar: 1.

- [ ] **Schritt 1: Prüfschritt.** In Fitch & Rosenfeld 2007 (URL bei S-LHL) und Gómez et al. 2005 (URL bei S-WNBD2005) die Definitionen nachlesen. Weicht eine ab, gilt das Paper; Definition, Tests und dieser Hinweis werden angepasst und die Abweichung im Commit genannt.
- [ ] **Schritt 2: Tests schreiben** (Tag `[rmetrics]`), alles 4/4, Raster 240, ein Takt, sofern nicht anders genannt:

```cpp
TEST_CASE ("son clave has LHL 4 and WNBD 2.8", "[rmetrics]")
{
    const auto p = riff::patternFromSteps ("x..x..x...x.x...", 240);
    REQUIRE (riff::lhlSyncopation (p, oneBarOfFourFour (240)) == 4);
    REQUIRE (riff::wnbd (p, oneBarOfFourFour (240)) == Catch::Approx (2.8).margin (1.0e-9));
}
```

  Weitere feste Erwartungen: `"x...x...x...x..."` LHL 0 und WNBD 0; `"xxxxxxxxxxxxxxxx"` LHL 0; `"..x...x...x...x."` LHL 7 und WNBD 4; Gallop `"x.xxx.xxx.xxx.xx"` IOI-Entropie 0,9183 (Toleranz 1e-4); ein einziger Abstandswert: Entropie 0; zwei identische Takte: Groove-Konsistenz 1; zwei Takte mit 2 abweichenden von 16 Positionen: 0,875; ein Takt 4/4 und ein Takt 7/8: 1. `patternFromSteps ("x..x", 240)` hat Dauern 720 und 240.

- [ ] **Schritt 3: Rot prüfen.** **Schritt 4: Implementieren.** **Schritt 5: Grün prüfen** mit `TEST-CORE "[rmetrics]"`.
- [ ] **Schritt 6: Commit.** `git commit -m "Add LHL, WNBD, IOI entropy and groove consistency"`

Herleitung der Son-Clave-Werte (Anschläge auf den Schritten 0, 3, 6, 10, 12): LHL: Schritt 3 (Gewicht -4) vor Schritt 4 (-2) zählt 2; Schritt 6 (-3) vor Schritt 8 (-1) zählt 2; Summe 4. WNBD: Schritt 3 hat T = 1/4 und endet nach dem nächsten Schlag, D = 8; Schritt 6 hat T = 1/2 und endet nach dem nächsten Schlag, D = 4; Schritt 10 hat T = 1/2 und endet auf dem nächsten Schlag, D = 2; Summe 14, geteilt durch 5 Anschläge.

---

### P2.3 [Sonnet]: Euklidische Rhythmen

**Files:** Create `core/include/riffcore/Euclid.h`, `core/src/Euclid.cpp`. Test `tests/core/EuclidTests.cpp`.

**Interfaces (Produces):**

```cpp
std::vector<bool> euclid (int k, int n, int rotation = 0);            // requires 1 <= k <= n
PatternSpan euclidPattern (int k, int n, int rotation, Tick grid);    // length n * grid
```

Regel (S-TOUSSAINT2005): Grundform `base[i] = ((i * k) % n) < k`. Rotation: `result[i] = base[(i + rotation) mod n]`, `rotation` darf negativ sein. Die Grundform ist eine Drehung der bei Toussaint notierten Muster (gleiche Halskette).

- [ ] **Schritt 1: Tests schreiben** (Tag `[euclid]`): als Text mit `x` und `.`: `euclid (3, 8)` = `x..x..x.`; `euclid (5, 8)` = `x.x.xx.x`; `euclid (2, 5)` = `x..x.`; `euclid (4, 16)` = `x...x...x...x...`; `euclid (3, 8, 3)` = `x..x.x..`; für alle `1 <= k <= n <= 32`: genau `k` Anschläge und größter minus kleinster zyklischer Abstand höchstens 1; `euclid (k, n, r)` und `euclid (k, n, r + n)` gleich; `euclidPattern (3, 8, 0, 240)` hat Länge 1920 und Dauern 720, 720, 480.
- [ ] **Schritt 2: Rot prüfen.** **Schritt 3: Implementieren.** **Schritt 4: Grün prüfen** mit `TEST-CORE "[euclid]"`.
- [ ] **Schritt 5: Commit.** `git commit -m "Add Euclidean rhythms with rotation"`

---

### P2.4 [Opus]: Zellen zu Phrasen

**Files:** Modify `core/include/riffcore/Cells.h`, `core/src/Cells.cpp`. Create `tests/fixtures/presets/rhythm-test.json`, `tests/support/TestPresets.h`. Test `tests/core/CellsTests.cpp`.

**Interfaces:**
- Consumes: `CellDef`, `PatternSpan`, `euclidPattern`, `Rng`, `RhythmParams`, `Explanation`.
- Produces:

```cpp
struct PhraseContext { RiffType type; Tick length; Tick grid; Tick minIoi; int bar = -1; };
PatternSpan buildPhrase (std::span<const CellDef> cells, const PhraseContext&, const RhythmParams&, Rng&, Explanation&);
```

Algorithmus für `source == Cells` (Motivlogik „Zelle -> Wiederholung“ nach Research Abschnitt 2):

1. `pos = 0`, `prev = keine`.
2. Solange `pos < length`: `fit` = Zellen, deren `types` den Typ enthalten, mit `length() <= length - pos` und `shortestNote() >= minIoi`, in Dateireihenfolge.
3. Ist `fit` leer: Rest `r = length - pos`. Bei `r >= minIoi` ein Anschlag mit Dauer `r`, sonst Pause. Eintrag `rhythm.fill`. Ende.
4. Ist `prev` in `fit` und `rng.chance (cellRepeatPermille)`: Zelle = `prev`.
5. Sonst: `pool = fit`. Enthält `fit` Zellen der Klasse `gallop` und `rng.chance (gallopPermille)`: `pool` = diese. Sonst, enthält `fit` Zellen der Klasse `tremolo` und `rng.chance (tremoloPermille)`: `pool` = diese. Zelle = `pool[rng.pick (Gewichte)]`. Die `chance`-Züge erfolgen nur, wenn die jeweilige Klasse in `fit` vorkommt.
6. Elemente anhängen; Pausen rücken nur `pos` vor. Hat die Zelle mindestens zwei klingende Elemente und `rng.chance (restPermille)`: das letzte klingende Element wird zur Pause (`rhythm.rest`).
7. Eintrag `rhythm.cell` mit `args["cell"]` und der Quelle der Zelle. `pos += Zellenlänge`, `prev = Zelle`.

Für `source == Euclid`: `euclidPattern (euclidK, euclidN, euclidRotation, grid)` wird aneinandergereiht und bei `length` abgeschnitten; Eintrag `rhythm.euclid` (S-TOUSSAINT2005). Ist ein Abstand kleiner als `minIoi`, Eintrag `rhythm.euclid.tooFast` und Rückfall auf den Zellen-Algorithmus.

- [ ] **Schritt 1: Tests schreiben** (Tag `[cells]`), Preset `rhythm-test.json`, Typ PedalTone, Länge 3840, Raster 240, `minIoi` 240, sofern nicht anders genannt: für Seeds 1..200 gilt: Dauern plus Pausen ergeben 3840, alle Anschläge im Bereich, sortiert, keine Überlappung, jeder Abstand >= `minIoi`; gleicher Seed zweimal ergibt dasselbe Muster und dieselben Erklärungseinträge; `gallopPermille = 1000` ergibt nur Zellen `gallop`/`revgallop`, solange eine passt; `cellRepeatPermille = 1000` ergibt eine einzige Zellen-ID im ganzen Takt; `restPermille = 1000` ergibt mindestens eine Lücke; Typ LongDurations nutzt nur `quarter`, `half`, `eighths`; `minIoi = 600` (300 BPM, Anfänger) ergibt für 200 Seeds ein gültiges Muster ohne Abstand unter 600 und der Aufruf endet (Review Focus 2); eine Zellenliste ohne passenden Typ ergibt genau einen Anschlag der Länge 3840 mit `rhythm.fill`; `source = Euclid`, k 5, n 16 ergibt 5 Anschläge.
- [ ] **Schritt 2: Rot prüfen.** **Schritt 3: Implementieren.** **Schritt 4: Grün prüfen** mit `TEST-CORE "[cells]"`.
- [ ] **Schritt 5: Commit.** `git commit -m "Add phrase builder from weighted rhythm cells"`

---

### P2.5 [Opus]: Sioros-Verschiebung und Steuerung von Dichte und Synkopierung

**Files:** Create `core/include/riffcore/Steer.h`, `core/src/Steer.cpp`. Test `tests/core/SteerTests.cpp`.

**Interfaces:**
- Consumes: `PatternSpan`, `MetricContext`, `lhlSyncopation`, `weightAt`, `Rng`.
- Produces:

```cpp
struct SteerContext { MetricContext metric; Tick minIoi; };
struct Move { int onsetIndex = 0; Tick newOnset = 0; };
std::vector<Move> syncopationMoves (const PatternSpan&, const SteerContext&);      // ascending by onsetIndex, then newOnset
std::vector<Move> desyncopationMoves (const PatternSpan&, const SteerContext&);
void applyMove (PatternSpan&, Move);
bool thin (PatternSpan&, const SteerContext&, Rng&, Explanation&);
bool fill (PatternSpan&, const SteerContext&, Rng&, Explanation&);
bool forceOnsetCount (PatternSpan&, const SteerContext&, int count, Rng&, Explanation&);
void steer (PatternSpan&, const SteerContext&, const RhythmParams&, Rng&, Explanation&);
```

Arbeitsdefinitionen (S-SIOROS2014; Zugbedingungen nach dem Prüfschritt aus dem Paper, `thin`/`fill`/`steer` `PRAXIS`):
- **Synkopierender Zug:** Ein Anschlag an Position p wird auf `q = p - d` vorgezogen. Nach Sioros & Guedes 2014, Abschnitt 4.1 (Prüfschritt P2.5): q ist der unmittelbar vorangehende Puls einer schnelleren metrischen Ebene (alle Positionen zwischen q und p sind schwächer als q), und die Verschiebung bleibt innerhalb eines Schlags (`d < Schlaglänge`; ursprünglich `d` in {grid, 2·grid, 4·grid}). Bedingungen: q im selben Takt, `w(q) < w(p)`, kein Anschlag in `[q, p)`, die neuen Abstände zum Vorgänger und Nachfolger sind >= `minIoi`. Die Note behält ihr Ende (Dauer + d). Reicht der Vorgänger über q hinaus, endet er bei q.
- **Entsynkopierender Zug:** Umkehrung (gleiche Bedingung zu q, p und Schlag). Ein Anschlag an q wandert auf `p = q + d`, wenn `w(p) > w(q)`, p im selben Takt, kein Anschlag in `(q, p]`, die Dauer danach >= `max (grid, minIoi)`. Endete der Vorgänger genau bei q, wird er bis p verlängert.
- **`thin`:** entfernt den Anschlag mit dem kleinsten Gewicht, nie den ersten des Musters; bei Gleichstand entscheidet `rng.below`. Endete der Vorgänger am entfernten Anschlag, übernimmt er dessen Dauer, sonst bleibt eine Pause. Eintrag `rhythm.thin`.
- **`fill`:** teilt die längste Note mit Dauer >= `2 * max (grid, minIoi)` (Gleichstand: `rng.below`) an der inneren Rasterposition mit dem größten Gewicht, bei der beide Teile >= `max (grid, minIoi)` sind (Gleichstand: früheste). Eintrag `rhythm.fill.split`.
- **`forceOnsetCount`:** `thin` bzw. `fill`, bis die Zahl stimmt; `false`, wenn ein Schritt nicht möglich ist.
- **`steer`:** (1) Bei `densityPermille >= 0`: Ziel = gerundet `Schritte * densityPermille / 1000`, Toleranz `max (1, Schritte / 20)`; `thin`/`fill` bis in Toleranz, höchstens 64 Schritte. (2) Bei `syncopationTarget >= 0`: Zielsumme = `syncopationTarget * Taktzahl`, Toleranz `syncopationTolerance * Taktzahl`. Liegt LHL darunter: einen Zug aus `syncopationMoves` per `rng.below` wählen und anwenden; darüber: aus `desyncopationMoves`. Bewegt der Zug LHL nicht in die gewünschte Richtung, wird er zurückgenommen und zählt als Schritt. Ende bei Ziel in Toleranz, leerer Zugliste oder 64 Schritten. Angewendete Züge: Einträge `rhythm.sioros.sync` bzw. `rhythm.sioros.desync` (S-SIOROS2014). Wird das Ziel nicht erreicht: Eintrag `rhythm.steer.partial` mit erreichtem Wert. Die Wahl eines mittleren Synkopenziels in Presets beruft sich auf S-WITEK2014.

- [ ] **Schritt 1: Prüfschritt.** Sioros & Guedes 2014 (URL bei S-SIOROS2014) lesen: Abschnitt zur Synkopierungs-Transformation. Weicht die Bedingung für Verschiebeweite oder Zielposition ab, gilt das Paper; Definition und Tests anpassen, Abweichung im Commit nennen.
- [ ] **Schritt 2: Tests schreiben** (Tag `[steer]`), 4/4, Raster 240: aus `"x...x...x...x..."` ergibt jeder Zug aus `syncopationMoves` ein Muster mit gleicher Anschlagszahl, gleicher Länge und LHL > 0; `applyMove` mit dem passenden Gegenzug stellt das Ausgangsmuster exakt wieder her; `"xxxxxxxxxxxxxxxx"` hat keine Züge; `steer` mit `syncopationTarget = 3`, Toleranz 1 bringt `"x...x...x...x..."` für Seeds 1..50 auf LHL 2..4; `steer` mit `densityPermille = 250` bringt `"xxxxxxxxxxxxxxxx"` auf 3..5 Anschläge; `steer` mit `densityPermille = 1000` bringt `"x.......x......."` bei `minIoi = 240` auf 15..16 Anschläge und bei `minIoi = 480` auf höchstens 8; nach jedem `steer` sind alle Abstände >= `minIoi` und die Länge unverändert; `forceOnsetCount (p, ctx, 10, ...)` liefert genau 10; `forceOnsetCount` mit 20 auf 16 Schritten liefert `false`; mit `densityPermille = -1` und `syncopationTarget = -1` bleibt das Muster unverändert.
- [ ] **Schritt 3: Rot prüfen.** **Schritt 4: Implementieren.** **Schritt 5: Grün prüfen** mit `TEST-CORE "[steer]"`.
- [ ] **Schritt 6: Commit.** `git commit -m "Add Sioros shifts and density/syncopation steering"`

---

### P2.6 [Opus]: Benannte Rhythmus-Operatoren

**Files:** Create `core/include/riffcore/Ops.h`, `core/src/Ops.cpp`. Test `tests/core/RhythmOpsTests.cpp`.

**Interfaces:**
- Consumes: `PatternSpan`, `SteerContext`, `syncopationMoves`, `desyncopationMoves`, `applyMove`, `OpId`.
- Produces:

```cpp
struct Op { OpId id = OpId::RhRotate; int a = 0; bool operator== (const Op&) const = default; };
std::optional<PatternSpan> applyRhythmOp (const PatternSpan&, Op, const SteerContext&);   // nullopt = not applicable
std::optional<Op> inverseOf (Op);
std::string opName (OpId);     // "rotate", "displace", "augment", "diminish", "fragment", "sioros-sync", "sioros-desync",
                               // "sequence", "invert", "retrograde", "pitch-augment", "pitch-fragment"
bool isRhythmOp (OpId);
```

Die Operatoren arbeiten auf der Folge der Segmente (Note oder Pause, je mit Dauer). Definitionen:

| OpId | Bedeutung von `a` | Wirkung | Umkehrung |
|---|---|---|---|
| `RhRotate` (S-LUCAS2018) | Anzahl Segmente | Die Segmentfolge wird um `a` nach links gedreht (negativ: rechts). | `RhRotate (-a)` |
| `RhDisplace` (S-LUCAS2018, S-GARZA2021) | Ticks, Vielfaches von `grid`, > 0 | Eine Pause der Länge `a` kommt an den Anfang, das Ende wird um `a` gekürzt. | keine; Rücknahme über den Rezeptverlauf |
| `RhAugment` | ungenutzt | Alle Dauern mal 2, bei `length` abgeschnitten. | keine |
| `RhDiminish` | ungenutzt | Alle Dauern durch 2, Folge zweimal hintereinander. Nicht anwendbar, wenn eine Dauer ungerade ist oder ein Abstand unter `minIoi` fällt. | keine |
| `RhFragment` | Anzahl Segmente, >= 1 | Die ersten `a` Segmente werden wiederholt, bis `length` gefüllt ist; das letzte wird abgeschnitten. | keine |
| `RhSiorosSync` (S-SIOROS2014) | Index | Zug `syncopationMoves[a mod Anzahl]`; ohne Züge nicht anwendbar. | der Gegenzug als `RhSiorosDesync` |
| `RhSiorosDesync` | Index | entsprechend mit `desyncopationMoves`. | der Gegenzug als `RhSiorosSync` |

Ein abgeschnittenes Segment kürzer als `max (grid, minIoi)` wird zur Pause. Operatoren ohne eigene Umkehrung sind über den Rezeptverlauf (P4.3) rücknehmbar; `inverseOf` liefert für sie `nullopt`, für die Sioros-Züge `nullopt` (der Gegenzug hängt vom Muster ab).

- [ ] **Schritt 1: Tests schreiben** (Tag `[rops]`), Raster 240, `minIoi` 120, G = `"x.xxx.xxx.xxx.xx"`: `RhRotate 1` auf G beginnt mit Dauern 240, 240, 480; `RhRotate 1` gefolgt von `RhRotate -1` ergibt G; `RhDisplace 240` auf G hat ersten Anschlag bei 240, Länge 3840 und 11 Anschläge; `RhAugment` auf G hat 6 Anschläge mit Dauern 960, 480, 480, 960, 480, 480; `RhDiminish` auf G hat 24 Anschläge; `RhDiminish` mit `minIoi = 240` ist `nullopt`; `RhFragment 2` auf Dauern 960, 480, 480, 1920 ergibt Anschläge mit Dauern 960, 480, 960, 480, 960; `RhSiorosSync 0` auf `"x...x...x...x..."` erhöht LHL und der passende `RhSiorosDesync` stellt das Muster wieder her; jeder anwendbare Operator erhält `length` und liefert sortierte, überlappungsfreie Anschläge mit Abständen >= `minIoi` (alle Operatoren, `a` in 1..4, 50 Muster aus `buildPhrase`); `inverseOf ({RhRotate, 3}) == Op {RhRotate, -3}`.
- [ ] **Schritt 2: Rot prüfen.** **Schritt 3: Implementieren.** **Schritt 4: Grün prüfen** mit `TEST-CORE "[rops]"`.
- [ ] **Schritt 5: Commit.** `git commit -m "Add named rhythm operators with inverses"`

---

### P2.7 [Opus]: Riff-Typen, Akzente, Artikulation

**Files:** Create `core/include/riffcore/RiffTypes.h`, `core/src/RiffTypes.cpp`. Test `tests/core/RiffTypesTests.cpp`.

**Interfaces:**
- Consumes: `Preset`, `Params`, `PatternSpan`, `SteerContext`, `thin`, `Event`, `Rng`.
- Produces:

```cpp
RiffType chooseRiffType (const Preset&, const Params&, Rng&, Explanation&);     // never returns Auto
struct TypeRules { bool open; bool staccatoBeforeGap; bool kickUnison; bool everyGridStep; Tick minDuration; };
TypeRules rulesFor (RiffType);
void applyTypeRules (PatternSpan&, RiffType, const SteerContext&, Rng&, Explanation&);
void applyAccents (PatternSpan&, RiffType, const SteerContext&, const RhythmParams&, Rng&, Explanation&);
void applyArticulation (std::vector<Event>&, std::span<const RiffType> typeOfSlot, const TechniqueParams&);
```

Regeln (Zuordnung Typ–Merkmal S-GARZA2021 nach Research Abschnitt 1; Zahlen `PRAXIS`):

| Typ | Feel laut Garza | `TypeRules` | Bedeutung |
|---|---|---|---|
| StraightOpen | normal | `open` | offene, gleichmäßige Unterteilung, kein Palm-Mute, LetRing |
| Breakdown | half | `staccatoBeforeGap`, `kickUnison` | Palm-Mute, Staccato vor Pausen, Kick spielt die Gitarrenanschläge mit |
| LongDurations | quarter/half | `open`, `minDuration = 1920` | lange Dauern, mindestens eine halbe Note |
| PedalTone | normal/double | keine | Pedal mit Ausbruchstönen |
| WeakBeatSyncopation | double | keine | Anschläge auf schwachen Positionen, Akzent darauf |
| Tremolo | quadruple/sextuple | `everyGridStep` | jeder Rasterschritt ein Anschlag |
| Compound | — | je Teil | Slot A nutzt `compoundA`, Slot B `compoundB` |

- `chooseRiffType`: `form.breakdown` ergibt Breakdown (`type.breakdownGenerator`). Sonst ein fester `rhythm.riffType`. Sonst gewichtete Wahl aus `preset.riffTypeWeights[feel]`; fehlt das Feel, die Summe der Gewichte über alle Feels (`type.noWeightsForFeel`). Eintrag `type.chosen` mit Typ, Feel und Quelle des Gewichts.
- `applyTypeRules`: bei `minDuration`: `thin`, bis jede Dauer >= `minDuration` ist oder ein Anschlag übrig bleibt. Bei `everyGridStep`: Das Muster wird durch Anschläge auf jedem Rasterschritt ersetzt, mit Schrittweite `s` = kleinstes Vielfaches von `grid` mit `s >= minIoi` (Eintrag `type.tremolo.slowed`, wenn `s > grid`).
- `applyAccents`: (1) Akzente aus Zellen bleiben. (2) Jeder Anschlag mit Gewicht >= `beatLevelWeight()` erhält mit `rng.chance (accentPermille)` einen Akzent, in Zeitreihenfolge gezogen. (3) Bei WeakBeatSyncopation erhält jeder Anschlag, der zur LHL-Summe beiträgt, einen Akzent.
- `applyArticulation` (läuft am Ende der Pipeline, nach der Tonzuweisung): Für Slots mit `open`-Typ nie PalmMute, stattdessen LetRing. Sonst nach `technique.palmMute`: `None` nichts; `All` alle; `AllButAccents` alle ohne Accent; `PedalOnly` Ereignisse mit `role == Pedal`, bei `role == Unassigned` alle ohne Accent. Bei `staccatoBeforeGap` erhält ein Ereignis Staccato, wenn nach seinem Ende eine Lücke folgt. PalmMute und LetRing schließen sich aus.

- [ ] **Schritt 1: Tests schreiben** (Tag `[types]`): `form.breakdown = true` liefert Breakdown unabhängig vom Seed; fester Typ wird zurückgegeben; über 2000 Seeds mit Gewichten 750/250 liegt der Anteil des ersten Typs zwischen 70 % und 80 %; nie `Auto`; `applyTypeRules` mit LongDurations auf G aus P2.6 ergibt nur Dauern >= 1920; Tremolo mit `minIoi = 240` ergibt 16 Anschläge je 4/4-Takt, mit `minIoi = 300` 8 Anschläge und `type.tremolo.slowed`; `accentPermille = 1000` setzt Akzente genau auf alle Anschläge an Viertelpositionen; `accentPermille = 0` setzt keine außer denen aus Zellen; `applyArticulation` mit `PedalOnly` und Rollen Pedal, Break, Pedal setzt PalmMute auf das erste und dritte; mit StraightOpen kein PalmMute und überall LetRing; Breakdown mit Lücke nach dem zweiten Ereignis setzt dort Staccato.
- [ ] **Schritt 2: Rot prüfen.** **Schritt 3: Implementieren.** **Schritt 4: Grün prüfen** mit `TEST-CORE "[types]"`.
- [ ] **Schritt 5: Commit.** `git commit -m "Add riff type selection, type rules, accents and articulation"`

---

### P2.8 [Opus]: Polymeter-Zyklus über Hypermeter

**Files:** Create `core/include/riffcore/Polymeter.h`, `core/src/Polymeter.cpp`. Test `tests/core/PolymeterTests.cpp`.

**Interfaces:**
- Consumes: `buildPhrase`, `applyRhythmOp`, `PatternSpan`.
- Produces:

```cpp
struct CycleResult { PatternSpan span; std::vector<Tick> cycleStarts; };
PatternSpan buildCycle (std::span<const CellDef>, RiffType, const RhythmParams&, Tick minIoi, Rng&, Explanation&);
CycleResult unrollCycle (const PatternSpan& cycle, Tick hyperLength, Seam, Tick grid, Tick minIoi, Explanation&);
```

Regeln:
- `buildCycle` (S-LUCAS2018: Zyklus eigener Länge, Rotation des Zyklus): `buildPhrase` mit `length = cycleSteps * grid`, danach `RhRotate` um `cycleRotation` Segmente. Beginnt das Ergebnis mit einer Pause, wird weitergedreht, bis ein Anschlag am Anfang steht.
- `unrollCycle`: Kopien des Zyklus ab 0, L, 2L ... über `hyperLength` (S-LUCAS2018: Zyklus läuft über das 4/4-Hypermeter und beginnt an dessen Grenze neu). `cycleStarts` nennt den Anfang jeder begonnenen Kopie. Der Anschlag an jedem Zyklusanfang erhält `Accent` (`PRAXIS`, siehe Ergebnis Prüfschritt).
- Naht am Ende, wenn ein Rest `r = hyperLength mod L` bleibt:
  - `Cut` (Research Abschnitt 4, „abgeschnitten an Grenze“): Die letzte Kopie wird bei `hyperLength` abgeschnitten.
  - `Pad` (`PRAXIS`): Nur vollständige Kopien. Der letzte Anschlag der letzten vollständigen Kopie wird bis `hyperLength` verlängert; endet der Zyklus mit einer Pause, bleibt der Rest Pause.
  - `Blend` (`PRAXIS`): Nach den vollständigen Kopien folgen die letzten `r` Ticks des Zyklus. Eine Note, die über den Anfang dieses Ausschnitts reicht, beginnt am Ausschnittsanfang.
  - Ein abgeschnittener Anschlag mit Restdauer unter `max (grid, minIoi)` wird zur Pause. Bei `r == 0` sind alle drei gleich.
- Eintrag `polymeter.cycle` mit `steps`, `copies`, `remainder`, `seam`.

Ergebnis Prüfschritt (Lucas 2018): Ein Riff wird am Ende des Formabschnitts „abgeschnitten, wo es gerade steht“; das stützt `Cut` (S-LUCAS2018). „blended“ meint bei Lucas, dass der Rhythmus über die Abschnittsgrenze in den nächsten Abschnitt weiterläuft, nicht das Einfügen des Zyklusschwanzes; „denied“ den Abbruch an der Stelle höchster Erwartung. `Pad` und `Blend` bleiben `PRAXIS`. Fußnote 6 erwähnt, dass Meshuggah die letzte Wiederholung manchmal verändert, um sie wieder ans Hypermeter anzugleichen (Notiz für `presets/genres/djent.json`, P4.7). Ein Akzent am Zyklusanfang ist bei Lucas keine Regel (Akzente hängen vom Kontext ab); die Akzentregel in `unrollCycle` ist deshalb `PRAXIS`.

- [ ] **Schritt 1: Prüfschritt.** Lucas 2018 (URL bei S-LUCAS2018) lesen: wie Zyklen am Hypermeter-Ende behandelt werden und was „aligned/denied/blended“ dort bezeichnet. Beschreibt Lucas damit ein Verhalten, das `Pad` oder `Blend` entspricht, erhält dieser Modus die Quelle S-LUCAS2018 im Erklärungseintrag. Beschreibt er etwas anderes (zum Beispiel das Verhältnis Riffanfang–Hypermeter), bleiben `Pad`/`Blend` `PRAXIS` und die Beobachtung kommt als Notiz in `presets/genres/djent.json` (P4.7). Die Enum-Namen bleiben.
- [ ] **Schritt 2: Tests schreiben** (Tag `[polymeter]`), Raster 240, Zyklus 23 Schritte (5520 Ticks), Hypermeter 8 Takte 4/4 (30720 Ticks, 5 volle Kopien, Rest 3120): `Cut`: `cycleStarts == {0, 5520, 11040, 16560, 22080, 27600}`, kein Anschlag ab 30720, kein Ende nach 30720, `span.length == 30720`; `Pad`: 5 Starts, kein Anschlag ab 27600; `Blend`: 5 Starts, die Anschläge ab 27600 sind die Zyklusanschläge ab 2400, um 25200 verschoben; Zyklus 16 Schritte über 4 Takte: alle drei Modi gleich; jeder Anschlag an einem `cycleStarts`-Wert hat `Accent`; `buildCycle` beginnt für Seeds 1..100 mit einem Anschlag bei 0 und hat die Länge `cycleSteps * grid`; alle Abstände >= `minIoi` auch über die Kopiengrenzen.
- [ ] **Schritt 3: Rot prüfen.** **Schritt 4: Implementieren.** **Schritt 5: Grün prüfen** mit `TEST-CORE "[polymeter]"`.
- [ ] **Schritt 6: Commit.** `git commit -m "Add polymeter cycles over a hypermeter with seam modes"`

---

### P2.9 [Opus]: Form und vollständige Rhythmusschicht

**Files:** Create `core/include/riffcore/Form.h`, `core/src/Form.cpp`. Test `tests/core/FormTests.cpp`.

**Interfaces:**
- Consumes: alles aus P2.1–P2.8, `SeedSet`, `substream`, `Preset`.
- Produces:

```cpp
struct SlotPlan { char label = 'A'; bool varied = false; int transpose = 0; Tick start = 0; Tick length = 0;
                  bool operator== (const SlotPlan&) const = default; };
struct RhythmLayer { std::vector<Onset> onsets; Tick length = 0; std::vector<SlotPlan> slots;
                     std::vector<int> slotOfOnset; std::vector<RiffType> typeOfSlot; std::vector<Tick> cycleStarts;
                     RiffType type = RiffType::PedalTone; Schema schema = Schema::Loop; };
std::vector<SlotPlan> planForm (const Params&, const Preset&, std::span<const Bar>, Rng&, Explanation&, Schema* chosen);
RhythmLayer buildRhythmLayer (const Params&, const Preset&, std::span<const Bar>, Tick minIoi, const SeedSet&, Explanation&);
RhythmLayer uniformGridLayer (const Params&, std::span<const Bar>, Tick minIoi);    // mode "pitch only"
```

Regeln für `planForm` (Schemata und „AA' am häufigsten“ S-EASLEY2015; Proportionen `PRAXIS`; T = Gesamtlänge):

| Schema | Slots | Bedingung |
|---|---|---|
| `AAAB` | A A A B, je T/4 | Slotgrenzen liegen auf Taktgrenzen, oder das Riff hat 1–2 gleiche Takte und T/4 ist ein Vielfaches eines Schlags |
| `ABB` | A (T/2), B (T/4), B (T/4) | wie AAAB |
| `AAPrime` | A, A' je T/2 | Grenze bei T/2 auf Taktgrenze oder auf einem Schlag |
| `Sequence` | 4 Slots A (bei weniger als 4 Takten 2), `transpose = sequencePlan[i mod Größe]` | wie AAAB bzw. AAPrime |
| `Loop` (S-LUCAS2018) | ein Slot A | immer möglich |

Zusätzliche Bedingung für alle mit wiederholtem A: Jeder A-Slot enthält dieselbe Folge von Taktarten. Ist ein gewähltes Schema nicht möglich: `AAPrime` versuchen, dann `Loop`; Eintrag `form.fallback`. `rhythm.polymeter == true` erzwingt `Loop` (`form.polymeterLoop`). `Schema::Auto`: gewichtete Wahl aus `preset.schemaWeights` unter den möglichen Schemata, gezogen aus `substream (seeds.rhythm, Stage::Form, 0)`. Eintrag `form.schema`.

Regeln für `buildRhythmLayer`:
1. `planForm`, dann `chooseRiffType` mit `substream (seeds.rhythm, Stage::RiffType, 0)`. Bei Compound: A-Slots `compoundA`, B-Slots `compoundB`.
2. Polymeter: `buildCycle` mit `substream (seeds.rhythm, Stage::Polymeter, 0)`, `steer` auf dem Zyklus, `applyAccents`, dann `unrollCycle` über T. Weiter bei Schritt 7.
3. Material je Label. Einheiten sind Takte, bei `cellLength > 0` Abschnitte dieser Länge innerhalb eines Takts. Für Einheit u des ersten Slots mit diesem Label: `buildPhrase` mit `substream (seeds.rhythm, Stage::RhythmCell, u)`; Label B nutzt den Index `1000 + u`. Ab der zweiten Einheit: Mit `chance (cellRepeatPermille)` aus `substream (seeds.rhythm, Stage::Form, 100 + u)` wird die erste Einheit übernommen, falls gleich lang.
4. `applyTypeRules`, dann `steer` über den ganzen Slot mit `substream (seeds.rhythm, Stage::RhythmSteer, Labelindex)`, dann `applyAccents`.
5. Wiederholte Slots sind Kopien. Bei `varied`: Der Schwanz (letztes Viertel des Slots, auf das Raster gerundet, mindestens ein Schlag) wird verändert. Anzahl Operatoren `1 + variationStrength / 400`. Je Operator aus `substream (seeds.rhythm, Stage::RhythmOps, k)`: `id = allowedOps[rng.below (Anzahl)]`; `a`: Rotate `rng.range (1, max (1, Segmente - 1))`, Displace `grid`, Fragment `rng.range (1, max (1, Segmente / 2))`, Sioros `rng.below (16)`, sonst 0. Ist er nicht anwendbar, die übrigen `allowedOps` in Listenreihenfolge versuchen. Eintrag `rhythm.op` mit `op` und `a`. Ist `allowedOps` leer oder nichts anwendbar: `rhythm.op.none`.
6. `form.ending == Lengthen` (S-EASLEY2015): Im letzten Slot werden die letzten zwei Anschläge zu einem verschmolzen. Eintrag `form.ending.lengthen`.
7. `slotOfOnset` und `typeOfSlot` füllen. Kein Anschlag reicht über eine Taktgrenze, außer bei Polymeter.

`uniformGridLayer`: ein Anschlag je Schritt `s` (kleinstes Vielfaches von `grid` mit `s >= minIoi`), ein Slot `Loop`, Typ aus `rhythm.riffType` (bei `Auto`: PedalTone).

- [ ] **Schritt 1: Tests schreiben** (Tag `[form]`), Preset `rhythm-test.json`: `AAAB` mit 4 Takten: die Anschläge der Slots 0, 1, 2 sind bis auf die Verschiebung gleich; `ABB`: Slots 1 und 2 gleich, Slot 0 doppelt so lang; `AAPrime`: Slot 1 stimmt in den ersten drei Vierteln mit Slot 0 überein und es gibt einen Eintrag `rhythm.op` oder `rhythm.op.none`; `AAAB` mit 3 Takten fällt zurück und schreibt `form.fallback`; `polymeter = true` ergibt `Loop` und nicht leere `cycleStarts`; `Ending::Lengthen` verringert die Anschlagszahl des letzten Slots um 1; für Seeds 1..200 und die Taktfolgen {4/4 x4}, {7/8 x4}, {5/4 x2}, {4/4, 7/8, 4/4, 7/8}: Länge = Summe der Takte, Anschläge sortiert und überlappungsfrei, Abstände >= `minIoi`, ohne Polymeter kein Anschlag über eine Taktgrenze (Review Focus 1), `slotOfOnset.size() == onsets.size()`; gleiche Eingaben zweimal ergeben dieselbe Schicht; ein anderes `seeds.pitch` bei gleichem `seeds.rhythm` ergibt dieselbe Schicht; `uniformGridLayer` bei Raster 240 und `minIoi` 240 hat 16 Anschläge je 4/4-Takt.
- [ ] **Schritt 2: Rot prüfen.** **Schritt 3: Implementieren.** **Schritt 4: Grün prüfen** mit `TEST-CORE "[form]"`, danach `TEST-ALL`.
- [ ] **Schritt 5: Commit und Push.** `git commit -m "Add riff form schemas and complete rhythm layer"`, danach Git-Ablauf Schritt 3.
