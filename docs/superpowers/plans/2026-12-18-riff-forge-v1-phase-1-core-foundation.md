# Phase 1: Kern-Grundlagen

Teil von `2026-12-18-riff-forge-v1.md`. Dort stehen Global Constraints, Quellen, Kurzbefehle und Git-Ablauf.

**Branch:** `phase-1-core-foundation`
**Ergebnis:** Zufallsgenerator, Zeitbasis, Datenmodell, Parameter, JSON, ein Textformat für Riffs und der Preset-Lader mit Quellenprüfung. Alles in `riffcore`, Namespace `riff`.

Jede neue `.cpp` wird in `CMakeLists.txt` bei `riffcore` bzw. `RiffCoreTests` eingetragen; das gehört zur jeweiligen Aufgabe und wird nicht eigens erwähnt.

---

### P1.1 [Sonnet]: Zufallsgenerator PCG32 mit Teilströmen

**Files:** Create `core/include/riffcore/Rng.h`, `core/src/Rng.cpp`. Test `tests/core/RngTests.cpp`.

**Interfaces (Produces):**

```cpp
namespace riff {
enum class Stage : std::uint32_t { Form = 1, RiffType, RhythmCell, RhythmSteer, RhythmOps, Polymeter,
                                   PitchCell, PitchAssign, PitchOps, Technique, Coupling, Humanize, Synth };
class Rng {
public:
    Rng (std::uint64_t seed, std::uint64_t stream) noexcept;
    std::uint32_t next() noexcept;
    std::uint32_t below (std::uint32_t bound) noexcept;                 // [0, bound), bound > 0
    int range (int lo, int hi) noexcept;                                // inclusive, lo <= hi
    bool chance (int permille) noexcept;                                // <=0 never, >=1000 always
    std::size_t pick (std::span<const int> weights) noexcept;           // negative counts as 0; all zero -> 0
};
Rng substream (std::uint64_t seed, Stage stage, std::uint32_t index = 0) noexcept;
}
```

Algorithmus (DEF, PCG32 XSH-RR nach `pcg_basic.c`), wörtlich umzusetzen:

```cpp
// state_ and inc_ are std::uint64_t
Rng::Rng (std::uint64_t seed, std::uint64_t stream) noexcept : state_ (0), inc_ ((stream << 1u) | 1u)
{ next(); state_ += seed; next(); }

std::uint32_t Rng::next() noexcept
{
    const std::uint64_t old = state_;
    state_ = old * 6364136223846793005ULL + inc_;
    const auto xorshifted = static_cast<std::uint32_t> (((old >> 18u) ^ old) >> 27u);
    const auto rot = static_cast<std::uint32_t> (old >> 59u);
    return (xorshifted >> rot) | (xorshifted << ((0u - rot) & 31u));
}

std::uint32_t Rng::below (std::uint32_t bound) noexcept
{
    const std::uint32_t threshold = (0u - bound) % bound;
    for (;;) { const auto r = next(); if (r >= threshold) return r % bound; }
}
```

`range` = `lo + below (hi - lo + 1)`. `chance (p)` = `below (1000) < p`. `pick`: Summe der Gewichte als `std::uint64_t`, muss < 2^32 sein; `r = below (sum)`; erster Index, dessen laufende Summe `r` übersteigt. `substream`: `Rng (seed, (std::uint64_t (stage) << 32) | index)`.

- [ ] **Schritt 1: Prüfschritt.** Auf pcg-random.org `pcg_basic.c` und die Ausgabe von `pcg32-demo` nachlesen und die Referenzwerte unten bestätigen.
- [ ] **Schritt 2: Tests schreiben**

```cpp
TEST_CASE ("pcg32 matches the reference output for seed 42 stream 54", "[rng]")
{
    riff::Rng r (42u, 54u);
    REQUIRE (r.next() == 0xa15c02b7u);
    REQUIRE (r.next() == 0x7b47f409u);
    REQUIRE (r.next() == 0xba1d3330u);
    REQUIRE (r.next() == 0x83d2f293u);
    REQUIRE (r.next() == 0xbfa4784bu);
}
```

  Weitere Tests, Tag `[rng]`: `below (7)` liefert in 10 000 Zügen nur 0..6 und jeden Wert mindestens 1000-mal; `pick ({0, 5, 0})` ist immer 1; `pick ({0, 0})` ist 0; `chance (0)` nie, `chance (1000)` immer; zwei `substream (9, Stage::PitchCell, 3)` liefern dieselbe Folge; `substream (9, Stage::PitchCell, 3)` und `(9, Stage::PitchCell, 4)` unterscheiden sich in den ersten 4 Werten.

- [ ] **Schritt 3: Rot prüfen.** `BUILD-CORE` scheitert an fehlendem `Rng.h`.
- [ ] **Schritt 4: Implementieren.**
- [ ] **Schritt 5: Grün prüfen.** `BUILD-CORE; TEST-CORE "[rng]"`.
- [ ] **Schritt 6: Commit.** `git commit -m "Add deterministic PCG32 generator with substreams"`

---

### P1.2 [Sonnet]: Zeitbasis, Taktarten, Dauer-Tokens

**Files:** Create `core/include/riffcore/Time.h`, `core/src/Time.cpp`. Test `tests/core/TimeTests.cpp`.

**Interfaces (Produces):**

```cpp
using Tick = std::int32_t;
inline constexpr Tick kPpq = 960;                       // ticks per quarter note (PRAXIS: divisible by 2^6, 3, 5)
struct TimeSig { int num = 4; int den = 4; Tick beatTicks() const; Tick barTicks() const; bool operator== (const TimeSig&) const = default; };
struct Meter { TimeSig sig; std::vector<int> grouping; };            // grouping in beats, sum == sig.num
Meter makeMeter (TimeSig sig, std::span<const int> grouping = {});   // empty or invalid grouping -> default
std::optional<Tick> parseDuration (std::string_view token);
std::string durationToken (Tick ticks);
struct Bar { TimeSig sig; Tick start = 0; };
std::vector<Bar> layoutBars (std::span<const TimeSig> pattern, int barCount);   // pattern repeats
```

Festlegungen:
- `beatTicks = 4 * kPpq / den`, `barTicks = num * beatTicks`. Erlaubt: `den` in {2, 4, 8, 16}, `num` 1..32.
- Dauer-Tokens (DEF): `"1"`=3840, `"2"`=1920, `"4"`=960, `"8"`=480, `"16"`=240, `"32"`=120. Endung `d` = punktiert (x 3/2), Endung `t` = Triole (x 2/3). Beispiele: `"8d"`=720, `"8t"`=320, `"16t"`=160. Rohwert: `"#600"`=600. `durationToken` liefert das Token, sonst die `#`-Form.
- Default-Gruppierung (PRAXIS): 4/4 -> {2,2}; 2/4 -> {2}; 3/4 -> {3}; 5/4 -> {3,2}; 6/8 -> {3,3}; 7/8 -> {2,2,3}; 9/8 -> {3,3,3}; 12/8 -> {3,3,3,3}; 5/8 -> {3,2}; 11/8 -> {3,3,3,2}; 13/8 -> {3,3,3,2,2}; alles andere: Zweiergruppen, bei ungeradem Zähler ist die letzte Gruppe 3.

- [ ] **Schritt 1: Tests schreiben** (Tag `[time]`): `TimeSig{7,8}.barTicks() == 3360`; `TimeSig{4,4}.barTicks() == 3840`; jedes Token oben mit seinem Wert; `parseDuration ("7")` ist `nullopt`; `durationToken (720) == "8d"`, `durationToken (600) == "#600"`; `makeMeter ({7,8}).grouping == {2,2,3}`; `makeMeter ({7,8}, {{3,2,2}}).grouping == {3,2,2}`; `makeMeter ({7,8}, {{4,4}})` fällt auf den Default zurück; `layoutBars ({{4,4},{7,8}}, 3)` hat Starts 0, 3840, 7200.
- [ ] **Schritt 2: Rot prüfen.** **Schritt 3: Implementieren.** **Schritt 4: Grün prüfen** mit `TEST-CORE "[time]"`.
- [ ] **Schritt 5: Commit.** `git commit -m "Add tick time base, meters and duration tokens"`

---

### P1.3 [Opus]: Datenmodell und Parameter

**Files:** Create `core/include/riffcore/Model.h`, `core/src/Model.cpp`, `core/include/riffcore/Params.h`, `core/src/Params.cpp`. Test `tests/core/ModelTests.cpp`, `tests/core/ParamsTests.cpp`.

**Interfaces (Produces).** Alle Strukturen haben `bool operator== (const T&) const = default;`.

```cpp
// Model.h
enum Artic : std::uint16_t { ArticNone = 0, PalmMute = 1, Accent = 2, Staccato = 4, Dead = 8, SlideIn = 16,
                             HammerOn = 32, PullOff = 64, Bend = 128, Pinch = 256, Tap = 512, LetRing = 1024 };
enum class Stroke : std::uint8_t { None, Down, Up };
enum class Role : std::uint8_t { Unassigned, Pedal, Root, Break, Chord };
struct Note { int midi = -1; int string = -1; int fret = -1; };   // string 0 = lowest-pitched string; -1 = not solved
struct Event { Tick onset = 0; Tick duration = 0; std::vector<Note> notes; std::uint16_t artic = 0;
               Stroke stroke = Stroke::None; Role role = Role::Unassigned; int slot = 0; };
enum class DrumVoice : std::uint8_t { Kick, Snare, HatClosed, Crash };
struct DrumHit { Tick onset = 0; DrumVoice voice = DrumVoice::Kick; std::uint8_t velocity = 100; };
struct Instrument { std::vector<int> openMidi; int frets = 24; int strings() const; };
Instrument standardTuning (int strings);                        // 6, 7 or 8
std::optional<Instrument> parseTuning (std::string_view text);  // "D2 A2 D3 G3 B3 E4", low to high
std::string tuningText (const Instrument&);
struct ExplainEntry { std::string stage; std::string ruleId; std::string source; int bar = -1;
                      std::map<std::string, std::string> args; };
using Explanation = std::vector<ExplainEntry>;
struct Riff { int engineVersion = kEngineVersion; std::vector<Bar> bars; std::vector<Event> events;
              std::vector<DrumHit> drums; Instrument instrument; int bpm = 120; Explanation explanation;
              Tick length() const; };
std::vector<std::string> checkInvariants (const Riff&);         // empty = valid
```

Festlegungen Modell:
- Standardstimmungen (DEF, MIDI mit C4 = 60): 6 Saiten `40 45 50 55 59 64` (E2 A2 D3 G3 B3 E4); 7 Saiten davor `35` (B1); 8 Saiten davor `30` (F#1). Notennamen mit `#` oder `b`, `midi = 12 * (Oktave + 1) + Tonklasse`.
- Ein Ereignis ohne Noten ist ein Anschlag ohne Tonhöhe (Modus „nur Rhythmus“). Pausen sind Lücken zwischen Ereignissen.
- `checkInvariants` meldet: Ereignisse nicht nach `onset` sortiert; `duration <= 0`; Überlappung zweier Ereignisse; Ereignis endet nach `length()`; zwei Noten eines Ereignisses auf derselben Saite; `fret` außerhalb `0..instrument.frets`; `midi != openMidi[string] + fret` bei gelöster Note. `stage` in `ExplainEntry` ist eines von `"form"`, `"rhythm"`, `"pitch"`, `"fretboard"`, `"technique"`, `"drums"`, `"regen"`.

```cpp
// Params.h
enum class Feel { Quarter, Half, Normal, Double, Triple, Quadruple, Sextuple, Octuple };            // S-GARZA2021
enum class RiffType { Auto, StraightOpen, Breakdown, LongDurations, PedalTone, WeakBeatSyncopation,
                      Tremolo, Compound };                                                           // S-GARZA2021
enum class RhythmSource { Cells, Euclid };
enum class Seam { Cut, Pad, Blend };
enum class Schema { Auto, AAAB, ABB, AAPrime, Sequence, Loop };                                      // S-EASLEY2015, Loop S-LUCAS2018
enum class Ending { None, Lengthen };                                                                // S-EASLEY2015
enum class Contour { Free, Ascending, Descending, Arch };
enum class ChordPlacement { None, Breaks, Accents, All };
enum class PalmMuteRule { None, PedalOnly, AllButAccents, All };
enum class PickingModel { Auto, Down, Alternate };
enum class SkillLevel { Beginner, Intermediate, Advanced, Custom };
enum class OpId { RhRotate, RhDisplace, RhAugment, RhDiminish, RhFragment, RhSiorosSync, RhSiorosDesync,
                  PiSequence, PiInvert, PiRetrograde, PiAugment, PiFragment };

struct GlobalParams { std::string presetId; int bpm = 120; std::vector<TimeSig> barSigs { {4, 4} };
                      std::vector<int> grouping; Feel feel = Feel::Normal; int riffBars = 4; int repeats = 4;
                      Instrument instrument = standardTuning (6); };
struct RhythmParams { RiffType riffType = RiffType::Auto; RiffType compoundA = RiffType::PedalTone;
                      RiffType compoundB = RiffType::StraightOpen; Tick grid = 240;
                      int densityPermille = -1; int syncopationTarget = -1; int syncopationTolerance = 1;
                      RhythmSource source = RhythmSource::Cells; int euclidK = 5; int euclidN = 16; int euclidRotation = 0;
                      Tick cellLength = 0; int cellRepeatPermille = 500;
                      bool polymeter = false; int cycleSteps = 23; int cycleRotation = 0; Seam seam = Seam::Cut;
                      int gallopPermille = 0; int tremoloPermille = 0; int restPermille = 0; int accentPermille = 0;
                      int swingPermille = 0; Tick swingUnit = 480; int humanizeTicks = 0; int humanizeVelocity = 0;
                      int variationStrength = 300;
                      std::vector<OpId> allowedOps { OpId::RhRotate, OpId::RhDisplace, OpId::RhFragment,
                                                     OpId::RhSiorosSync, OpId::RhSiorosDesync }; };
struct PitchParams { int rootMidi = -1; std::string scaleId = "aeolian"; int outOfScalePermille = 0;
                     std::array<int, 12> intervalWeights { 1000,1000,1000,1000,1000,1000,1000,1000,1000,1000,1000,1000 };
                     std::array<int, 13> stepWeights { 300,1000,1000,700,700,500,400,400,200,200,100,100,200 };
                     int pedalPermille = 600; int pedalString = 0; bool pedalOpen = true;
                     std::string chordId = "power5"; ChordPlacement chordOn = ChordPlacement::Breaks;
                     int ambitusLow = 0; int ambitusHigh = 12; int positionFret = -1;
                     Contour contour = Contour::Free; int regressionPermille = 300; int postSkipReversalPermille = 500;
                     int skipThreshold = 3; int strongBeatStabilityPermille = 800;
                     int cellLength = 4; Tick holdTicks = 1920; int pitchCycleLength = 0; bool callResponse = false;
                     std::vector<int> rootPlan { 0 }; std::vector<int> sequencePlan { 0, 2 };
                     std::vector<OpId> allowedOps { OpId::PiSequence, OpId::PiInvert, OpId::PiRetrograde, OpId::PiFragment }; };
struct TechniqueParams { PalmMuteRule palmMute = PalmMuteRule::PedalOnly; bool openStrings = true;
                         int slidePermille = 0; int bendPermille = 0; int pinchPermille = 0; int legatoPermille = 0;
                         int tapPermille = 0; int deadPermille = 0; PickingModel picking = PickingModel::Auto; };
struct FormParams { Schema schema = Schema::Auto; Ending ending = Ending::None; bool breakdown = false; };
struct PlayabilityParams { SkillLevel level = SkillLevel::Intermediate; int maxSpan = 4; int maxFret = 15;
                           int maxShiftsPerBar = 2; int maxDownpickNpsX10 = 60; int maxAlternateNpsX10 = 120; };
struct Params { GlobalParams global; RhythmParams rhythm; PitchParams pitch; TechniqueParams technique;
                FormParams form; PlayabilityParams playability; };

struct SeedSet { std::uint64_t rhythm = 1; std::uint64_t pitch = 1; };   // rhythm side and pitch side draw independently

struct ParamIssue { std::string path; std::string message; };
std::vector<ParamIssue> validate (const Params&);
Params sanitize (const Params&);          // validate (sanitize (p)) is always empty
```

Alle Zahlen-Defaults in diesen Strukturen sind `PRAXIS` (Programm-Defaults); Presets überschreiben sie mit eigener Quelle. `-1` bei `densityPermille` und `syncopationTarget` heißt „nicht steuern, die Zellen bestimmen“. `rootMidi == -1` heißt „tiefste Leersaite“. `cellLength == 0` heißt „ein Takt“. `pitchCycleLength == 0` heißt „wie der Rhythmuszyklus“.

Gültigkeitsgrenzen für `validate` und Korrektur durch `sanitize` (auf die Grenze klemmen, sofern nicht anders genannt): `bpm` 30..400; `riffBars` 1..32; `repeats` 1..16; `barSigs` nicht leer, jede Taktart gültig nach P1.2 (sonst 4/4); `instrument.strings()` 6..8 (sonst `standardTuning (6)`), `openMidi` aufsteigend, `frets` 12..30; `grid` in {480, 320, 240, 160, 120} (sonst 240); alle `*Permille` 0..1000, außer `densityPermille` -1..1000; `syncopationTarget` -1..40; `euclidN` 2..64, `euclidK` 1..`euclidN`; `cycleSteps` 2..256; `cellLength` 0 oder Vielfaches von `grid`; `swingUnit` in {480, 240}; `humanizeTicks` 0..60; `humanizeVelocity` 0..40; `intervalWeights` und `stepWeights` je 0..10000, mindestens ein Wert > 0 (sonst alle 1000); `ambitusLow` -12..24, `ambitusHigh` > `ambitusLow`, höchstens 36; `pedalString` < Saitenzahl; `positionFret` -1..24; `skipThreshold` 1..12; `pitch.cellLength` 1..16; `holdTicks` > 0 und Vielfaches von `grid`; `rootPlan`, `sequencePlan` nicht leer, Werte -12..12; `maxSpan` 2..7; `maxFret` 5..`frets`; `maxShiftsPerBar` 0..8; `maxDownpickNpsX10` 20..120; `maxAlternateNpsX10` 40..240.

- [ ] **Schritt 1: Tests schreiben.** Tag `[model]`: `standardTuning (8).openMidi == {30,35,40,45,50,55,59,64}`; `parseTuning ("D2 A2 D3 G3 B3 E4")->openMidi.front() == 38`; `parseTuning ("H2")` ist `nullopt`; `tuningText (standardTuning (6)) == "E2 A2 D3 G3 B3 E4"`; je ein Riff pro Invariante oben, das genau diese Meldung auslöst; ein gültiges Riff liefert eine leere Liste. Tag `[params]`: `validate (Params{})` ist leer; je Grenze oben ein Fall, der genau einen Eintrag mit dem richtigen `path` (Punktschreibweise wie `"rhythm.euclidK"`) liefert; `validate (sanitize (p))` ist leer für 500 Parametersätze, deren Felder aus `Rng (1, 1)` mit `range (-100000, 100000)` gefüllt sind; `sanitize` ändert gültige `Params` nicht.
- [ ] **Schritt 2: Rot prüfen.** **Schritt 3: Implementieren.** **Schritt 4: Grün prüfen** mit `TEST-CORE "[model],[params]"`.
- [ ] **Schritt 5: Commit.** `git commit -m "Add riff data model and full parameter set with validation"`

---

### P1.4 [Sonnet]: JSON für Modell und Parameter

**Files:** Create `core/include/riffcore/Json.h`, `core/src/Json.cpp`. Test `tests/core/JsonTests.cpp`.

**Interfaces:**
- Consumes: alle Typen aus P1.2 und P1.3.
- Produces:

```cpp
using Json = nlohmann::ordered_json;
Json toJson (const Params&);            Json toJson (const Riff&);
struct JsonError { std::string path; std::string message; };
bool fromJson (const Json&, Params& out, std::vector<JsonError>& errors);   // missing keys keep defaults
bool fromJson (const Json&, Riff& out, std::vector<JsonError>& errors);
std::map<std::string, Json> flatten (const Json&);   // "rhythm.grid" -> 240; arrays are leaves
std::string enumName (Feel); /* and one overload per enum of P1.3 */   template <class E> std::optional<E> enumFromName (std::string_view);
```

Festlegungen: Schlüssel heißen wie die Felder, verschachtelt wie die Strukturen (`{"global":{"bpm":120,...},"rhythm":{...}}`). Aufzählungen als Text mit dem Namen des Enumerators (`"PedalTone"`). `TimeSig` als `"7/8"`. `Instrument` als `{"tuning":"E2 A2 D3 G3 B3 E4","frets":24}`. `artic` als Liste von Namen. Unbekannte Schlüssel sind ein Fehler mit Pfad; falscher Typ ist ein Fehler mit Pfad; fehlende Schlüssel behalten den Default. Nach `fromJson` für `Params` wird nicht automatisch `sanitize` aufgerufen.

- [ ] **Schritt 1: Tests schreiben** (Tag `[json]`): `fromJson (toJson (p))` ergibt `p` für `Params{}` und für einen Satz, in dem jedes Feld vom Default abweicht; dasselbe für ein Riff mit zwei Takten, Akkord, allen Artikulationen und Drums; `{"rhythm":{"grdi":240}}` liefert einen Fehler mit `path == "rhythm.grdi"`; `{"global":{"bpm":"schnell"}}` liefert `path == "global.bpm"`; kein Aufruf wirft eine Ausnahme, auch nicht bei `Json::parse ("[1,2]")` als Eingabe; `flatten (toJson (Params{}))` enthält `"pitch.pedalPermille"` und `"global.barSigs"`.
- [ ] **Schritt 2: Rot prüfen.** **Schritt 3: Implementieren.** **Schritt 4: Grün prüfen** mit `TEST-CORE "[json]"`.
- [ ] **Schritt 5: Commit.** `git commit -m "Add JSON round trip for parameters and riffs"`

---

### P1.5 [Sonnet]: Textformat RiffText

Ein kompaktes, von Menschen lesbares Format. Es dient für selbst komponierte Referenz-Riffs, Golden-Dateien und Tests.

**Files:** Create `core/include/riffcore/RiffText.h`, `core/src/RiffText.cpp`. Test `tests/core/RiffTextTests.cpp`.

**Interfaces (Produces):**

```cpp
struct RiffTextError { int line = 0; std::string message; };
std::optional<Riff> parseRiffText (std::string_view text, std::vector<RiffTextError>& errors);
std::string printRiffText (const Riff&, bool includeDrums = true);
```

Format (DEF):

```
tuning: E2 A2 D3 G3 B3 E4
bpm: 180
4/4 | 8:6/0m 16:6/0m 16:6/0m 8:5/2+4/4> 8:6/0m 4:6/1m 4:r |
7/8 | 8:x 8:x 4:x 8d:x 16:x 8:r |
drums: K@0 H@0 S@960
```

- Kopfzeilen `tuning:` und `bpm:` sind Pflicht. Jede Taktzeile beginnt mit der Taktart, Takte stehen zwischen `|`. Mehrere Takte gleicher Taktart dürfen in einer Zeile stehen.
- Token: `DAUER:KÖRPER[KENNZEICHEN]`. `DAUER` ist ein Token aus P1.2. `KÖRPER`: `r` Pause, `x` Anschlag ohne Tonhöhe, `~` Fortsetzung einer Note aus dem vorigen Takt (nur am Taktanfang), sonst `Saite/Bund`, mehrere mit `+`. Saite 1 ist die höchste (TAB-Zählung); intern `string = Saitenzahl - Saite`.
- Kennzeichen in dieser Reihenfolge, jeweils optional: `m` PalmMute, `>` Accent, `.` Staccato, `x` Dead, `s` SlideIn, `h` HammerOn, `p` PullOff, `b` Bend, `*` Pinch, `t` Tap, `l` LetRing, danach `d` oder `u` für den Anschlag.
- Die Dauern eines Takts ergeben genau die Taktlänge, sonst Fehler mit Zeilennummer. Eine Note, die über die Taktgrenze reicht, steht im ersten Takt mit dem Rest bis zur Grenze und setzt sich mit `~`-Tokens fort; der Parser fügt sie zu einem Ereignis zusammen.
- `drums:` ist optional: `K` Kick, `S` Snare, `H` HatClosed, `C` Crash, je `@Tick`, optional `/Anschlagstärke`.
- `printRiffText` schreibt genau dieses Format, einen Takt je Zeile; `midi` ergibt sich aus Stimmung, Saite und Bund. `role`, `slot` und `explanation` werden nicht geschrieben.

- [ ] **Schritt 1: Tests schreiben** (Tag `[rifftext]`): das Beispiel oben ohne die 7/8-Zeile ergibt 6 Ereignisse (die Pause ist keines), das vierte hat zwei Noten mit `midi` 47 und 54 und `Accent`, das erste `PalmMute`, `length() == 3840`; die 7/8-Zeile allein ergibt 5 Ereignisse ohne Noten und `length() == 3360`; `printRiffText (*parseRiffText (t)) == t` für das Beispiel in Normalform; ein Takt mit Summe 3600 in 4/4 liefert einen Fehler mit der richtigen Zeile; `8:9/0` auf 6 Saiten liefert einen Fehler; eine Note `2:6/0` am Ende eines Takts mit 480 Rest wird als `8:6/0` plus `4d:~` im Folgetakt gedruckt; jede Rückgabe von `parseRiffText` besteht `checkInvariants`.
- [ ] **Schritt 2: Rot prüfen.** **Schritt 3: Implementieren.** **Schritt 4: Grün prüfen** mit `TEST-CORE "[rifftext]"`.
- [ ] **Schritt 5: Commit.** `git commit -m "Add RiffText format for reference riffs and golden files"`

---

### P1.6 [Opus]: Presets mit Quellenpflicht

**Files:**
- Create: `core/include/riffcore/Preset.h`, `core/src/Preset.cpp`
- Create: `core/include/riffcore/Cells.h`, `core/src/Cells.cpp` (hier nur Datentyp und Parser; `buildPhrase` folgt in P2.4)
- Create: `core/include/riffcore/Metrics.h` (hier nur `Range` und `MetricTargets`; Funktionen folgen in P3.8)
- Create: `presets/sources.json`
- Create: `tests/fixtures/presets/minimal.json`, `tests/fixtures/presets/broken-*.json`
- Test: `tests/core/PresetTests.cpp`

**Interfaces:**
- Consumes: `Params`, `Json`, `flatten`, `parseDuration`.
- Produces:

```cpp
// Cells.h
struct CellElem { Tick duration = 0; bool rest = false; bool accent = false; };
struct CellDef { std::string id; std::vector<CellElem> elems; std::vector<RiffType> types; std::string cls;
                 int weight = 1000; std::string source; Tick length() const; Tick shortestNote() const; };
std::optional<CellElem> parseCellToken (std::string_view token);   // "8", "16t", "r8", "8>"

// Metrics.h
struct Range { double lo = 0; double hi = 0; std::string source; bool set = false; };
struct MetricTargets { Range lhlPerBar, wnbd, ioiEntropy, pitchClassEntropy, grooveConsistency, playabilityCostPerNote; };

// Preset.h
struct SourceInfo { std::string key; std::string citation; std::string url; std::string carries; };
struct SourceRegistry { std::map<std::string, SourceInfo> entries; bool known (std::string_view key) const; };
struct LoadError { std::string path; std::string message; };
std::optional<SourceRegistry> loadSources (const Json&, std::vector<LoadError>&);
struct Preset {
    std::string id, name;
    Params defaults;
    std::map<std::string, std::string> provenance;    // param path -> source key of the value
    std::map<std::string, std::string> basis;         // param path -> source key of the underlying rule (optional)
    std::map<std::string, std::string> notes;         // param path -> free text
    int tempoLo = 0, tempoHi = 0; std::string tempoSource;
    std::map<Feel, std::map<RiffType, int>> riffTypeWeights;
    std::map<Schema, int> schemaWeights;
    std::vector<CellDef> cells;
    MetricTargets targets;
    std::string sourceOf (std::string_view paramPath) const;   // preset value or "PRAXIS"
};
std::optional<Preset> loadPreset (const Json&, const SourceRegistry&, std::vector<LoadError>&);
```

Dateiformat eines Presets:

```json
{
  "format": "riff-forge-preset", "version": 1, "id": "minimal", "name": "Minimal",
  "params": {
    "global.bpm":   { "value": 120, "source": "PRAXIS", "note": "frei gewählt" },
    "rhythm.grid":  { "value": 240, "source": "PRAXIS" }
  },
  "tempoRange": { "value": [100, 140], "source": "PRAXIS" },
  "riffTypeWeights": { "Normal": { "PedalTone": { "value": 1000, "source": "S-GARZA2021" } } },
  "schemaWeights": { "AAPrime": { "value": 1000, "source": "S-EASLEY2015" } },
  "cells": [ { "id": "eighths", "tokens": ["8", "8"], "types": ["PedalTone"], "class": "straight",
               "weight": 1000, "source": "PRAXIS" } ],
  "targets": { "lhlPerBar": { "value": [0, 4], "source": "PRAXIS-REF" } }
}
```

Regeln des Laders:
- `params` ist eine flache Liste mit den Pfaden aus `flatten (toJson (Params{}))`. Die Werte werden über `Params{}` gelegt, das Ergebnis muss `validate` ohne Eintrag bestehen. Unbekannter Pfad, falscher Typ und jeder `validate`-Eintrag sind Fehler mit Pfad.
- `source` beschreibt den Wert selbst. Steht die Zahl nicht in der Quelle, sondern nur die Regel dahinter (Beispiel: „Thrash nutzt Gallops“ ist belegt, der Anteil 350 Promille nicht), lautet `source` `PRAXIS` und das optionale Feld `basis` nennt das Kürzel der Regelquelle. `basis` muss, wenn vorhanden, im Register stehen. Bei Zellen belegt `source` das Muster; Zellgewichte sind immer `PRAXIS`.
- Jeder Wert steht in einem Objekt mit `value` und `source`. Fehlt `source`, ist es leer oder weder im Register noch eines von `PRAXIS`, `PRAXIS-REF`, `DEF`: Fehler `missing or unknown source` mit Pfad. Das gilt für `params`, `tempoRange`, jedes Gewicht, jede Zelle und jeden Zielbereich.
- Zellen: Tokens nach P1.2 mit Vorsatz `r` für Pause und Endung `>` für Akzent. Mindestens ein klingendes Element. `class` ist eines von `""`, `"straight"`, `"gallop"`, `"tremolo"`, `"break"`, `"long"`, `"sync"`.
- Pflicht: mindestens eine Zelle, mindestens ein Riff-Typ-Gewicht > 0, `id` aus `[a-z0-9-]+`. Ein Zielbereich braucht `lo <= hi`.
- `sourceOf (path)`: Eintrag aus `provenance`, sonst `"PRAXIS"`.
- `presets/sources.json`: `{"format":"riff-forge-sources","version":1,"sources":[{"key":"S-GARZA2021","citation":"...","url":"...","carries":"..."}]}` mit genau den Zeilen der Tabelle „Quellen“ im Hauptdokument, Text und URLs wörtlich.

- [ ] **Schritt 1: Tests schreiben** (Tag `[preset]`): `presets/sources.json` lädt, enthält `S-GARZA2021`, `S-LUCAS2018`, `S-EASLEY2015` und alle weiteren Kürzel der Tabelle; `minimal.json` lädt ohne Fehler, `defaults.global.bpm == 120`, `sourceOf ("global.bpm") == "PRAXIS"`, `sourceOf ("pitch.pedalPermille") == "PRAXIS"`, `cells[0].length() == 960`; je eine Datei `broken-*.json` mit genau einem Mangel und der erwarteten Meldung samt Pfad: fehlende Quelle bei einem Parameter (`params.global.bpm`), unbekanntes Kürzel `S-ERFUNDEN`, unbekannter Parameterpfad, Wert außerhalb der Grenze (`global.bpm` = 9000), Zelle ohne klingendes Element, alle Riff-Typ-Gewichte 0, kein JSON-Objekt; `parseCellToken ("r8")` ist Pause mit 480, `parseCellToken ("16>")` hat `accent`.
- [ ] **Schritt 2: Test für alle ausgelieferten Presets** (Tag `[preset]`): jede `*.json` in `RIFF_PRESETS_DIR/genres` lädt ohne Fehler. Der Ordner ist jetzt leer; der Test läuft trotzdem und greift ab Phase 4.
- [ ] **Schritt 3: Rot prüfen.** **Schritt 4: Implementieren.** **Schritt 5: Grün prüfen** mit `TEST-CORE "[preset]"`, danach `TEST-ALL`.
- [ ] **Schritt 6: Commit und Push.** `git commit -m "Add preset format with mandatory source per value"`, danach Git-Ablauf Schritt 3.
