# Phase 5: Export

Teil von `2026-12-18-riff-forge-v1.md`. Dort stehen Global Constraints, Quellen, Kurzbefehle und Git-Ablauf.

**Branch:** `phase-5-export`
**Ergebnis:** Aus einem Riff entstehen Notenschreibweise, eine Zeitliste für Wiedergabe und MIDI, ASCII-TAB, MusicXML mit TAB und eine MIDI-Datei mit getrennten Spuren. Alle Exporte lesen nur das Modell.

Formate sind Definitionen (`DEF`), Anschlagstärken und Schreibkonventionen `PRAXIS`.

---

### P5.1 [Opus]: Notenschreibweise

**Files:** Create `core/include/riffcore/Spelling.h`, `core/src/Spelling.cpp`. Test `tests/core/SpellingTests.cpp`.

**Interfaces (Produces):**

```cpp
struct Glyph { Tick onset = 0; Tick duration = 0; int eventIndex = -1;      // -1 = rest
               bool tieFromPrev = false; bool tieToNext = false;
               int type = 4;                                               // 1, 2, 4, 8, 16, 32
               int dots = 0; bool triplet = false; bool irregular = false; };
struct NotatedBar { TimeSig sig; Tick start = 0; std::vector<Glyph> glyphs; };
std::vector<NotatedBar> spell (const Riff&);
std::string typeName (int type);     // "whole", "half", "quarter", "eighth", "16th", "32nd"
```

Regeln (Schreibkonvention `PRAXIS`):
1. Die Zeitachse wird in Abschnitte zerlegt: Ereignisse und die Lücken dazwischen (Pausen).
2. Jeder Abschnitt wird an Taktgrenzen geteilt.
3. Ein Abschnitt, der nicht auf einem Schlag beginnt und über den nächsten Schlag reicht, wird an diesem Schlag geteilt. Das wiederholt sich für den Rest.
4. Jedes Teilstück wird in Notenwerte zerlegt, größter zuerst. Gerade Werte in Ticks: 3840, 2880, 1920, 1440, 960, 720, 480, 360, 240, 180, 120 (Werte mit Faktor 3 sind einfach punktiert). Ist das Teilstück oder sein Abstand zum Schlag kein Vielfaches von 120, gelten die Triolenwerte 640, 320, 160, 80 mit `triplet = true`.
5. Teile desselben Ereignisses werden mit Bindebögen verbunden (`tieToNext`, `tieFromPrev`). Pausen haben keine Bögen.
6. Bleibt ein Rest, der in keine Tabelle passt, entsteht ein Zeichen mit dem nächstkleineren Wert und `irregular = true`.

- [ ] **Schritt 1: Tests schreiben** (Tag `[spelling]`), 4/4: Note mit 1200 Ticks auf Schlag 1: Viertel gebunden an Sechzehntel; 720 Ticks auf einem Schlag: ein punktiertes Achtel; Note ab Tick 240 mit 960 Ticks: punktiertes Achtel gebunden an Sechzehntel; Note ab 3360 mit 960 Ticks über die Taktgrenze: Achtel im ersten Takt gebunden an Achtel im zweiten; Lücke von 1920 ab Schlag 3: eine halbe Pause; drei Triolenachtel: drei Zeichen `type 8`, `triplet`; ein Takt 7/8 mit einer Note über den ganzen Takt: Summe der Zeichen 3360; für alle Golden-Fälle aus P4.9 und Seeds 1..100 je Preset: je Takt ergibt die Summe der Dauern die Taktlänge, kein Zeichen ist `irregular`, jedes Ereignis kommt mindestens einmal vor.
- [ ] **Schritt 2: Rot prüfen.** **Schritt 3: Implementieren.** **Schritt 4: Grün prüfen** mit `TEST-CORE "[spelling]"`.
- [ ] **Schritt 5: Commit.** `git commit -m "Add rhythmic spelling with ties, dots and triplets"`

---

### P5.2 [Sonnet]: Zeitliste für Wiedergabe und MIDI

**Files:** Create `core/include/riffcore/Performance.h`, `core/src/Performance.cpp`. Test `tests/core/PerformanceTests.cpp`.

**Interfaces (Produces):**

```cpp
struct PerfParams { int velAccent = 118; int velNormal = 100; int velPalmMute = 84; int velDead = 60;
                    int staccatoPermille = 500; };                          // all PRAXIS
struct PerfNote { Tick on = 0; Tick off = 0; int midi = 0; std::uint8_t velocity = 100; int string = 0;
                  std::uint16_t artic = 0; int eventIndex = 0; };
struct PerfDrum { Tick on = 0; DrumVoice voice = DrumVoice::Kick; std::uint8_t velocity = 100; };
struct Performance { std::vector<PerfNote> notes; std::vector<PerfDrum> drums; Tick riffLength = 0; int repeats = 1;
                     int bpm = 120; std::vector<Bar> bars; Tick totalLength() const; };
Performance buildPerformance (const Riff&, const Params&, int repeats, std::uint64_t humanizeSeed, const PerfParams& = {});
int gmDrumNote (DrumVoice);          // Kick 36, Snare 38, HatClosed 42, Crash 49 (DEF, General MIDI)
```

Regeln:
- Je Wiederholung werden alle Ereignisse um `k * riffLength` versetzt. `bars` enthält die Takte aller Wiederholungen.
- Anschlagstärke: Dead `velDead`, sonst Accent `velAccent`, sonst PalmMute `velPalmMute`, sonst `velNormal`.
- Ende: Staccato `on + duration * staccatoPermille / 1000`, sonst `on + duration`. Mindestens `on + 1`. Eine Note endet spätestens beim nächsten Beginn auf derselben Saite.
- Ereignis ohne Noten: eine Note auf der Leersaite `pitch.pedalString` mit PalmMute.
- Swing (`swingPermille > 0`): Jeder Beginn und jedes Ende, dessen Position im Takt modulo `2 * swingUnit` gleich `swingUnit` ist, verschiebt sich um `swingUnit * swingPermille / 3000` nach hinten. Gilt auch für Drums.
- Humanisierung (`humanizeTicks > 0` oder `humanizeVelocity > 0`): je Ereignis, in Zeitreihenfolge, aus `Rng (humanizeSeed, Stage::Humanize)`: Versatz `range (-humanizeTicks, humanizeTicks)` für alle Noten des Ereignisses, Anschlagstärke plus `range (-humanizeVelocity, humanizeVelocity)`, begrenzt auf 1..127. Beginn nie unter 0 und nie vor dem Beginn des vorigen Ereignisses. Drums werden nicht humanisiert.
- Das Modell selbst bleibt unverändert; Swing und Humanisierung gibt es nur in der Zeitliste.
- Sortierung: `on`, dann `string`.

- [ ] **Schritt 1: Tests schreiben** (Tag `[performance]`): Gallop-Takt, `repeats = 2`: 24 Noten, `totalLength() == 7680`, die 13. Note beginnt bei 3840; Stärken 118/100/84/60 je Kennzeichen; Staccato-Achtel endet nach 240 Ticks; zwei Noten auf derselben Saite überlappen nie; Ereignis ohne Noten ergibt `midi` der tiefsten Leersaite mit PalmMute; `swingPermille = 1000`, `swingUnit = 480`: ein Beginn bei 480 liegt bei 640, einer bei 960 bleibt; `humanizeTicks = 10`: jeder Beginn weicht höchstens 10 ab, die Reihenfolge der Ereignisse bleibt, gleicher `humanizeSeed` ergibt dieselbe Liste, ein anderer eine andere; ohne Swing und Humanisierung sind alle Zeiten die des Modells; `gmDrumNote` liefert 36, 38, 42, 49.
- [ ] **Schritt 2: Rot prüfen.** **Schritt 3: Implementieren.** **Schritt 4: Grün prüfen** mit `TEST-CORE "[performance]"`.
- [ ] **Schritt 5: Commit.** `git commit -m "Add performance list with swing, humanisation and repeats"`

---

### P5.3 [Sonnet]: ASCII-TAB

**Files:** Create `core/include/riffcore/AsciiTab.h`, `core/src/AsciiTab.cpp`. Test `tests/core/AsciiTabTests.cpp`, Golden `tests/golden/ascii/*.txt`.

**Interfaces:**
- Consumes: `Riff`, `spell`, `analysisGrid`, `tuningText`.
- Produces: `struct AsciiOptions { int maxWidth = 100; std::string title; };` und `std::string toAsciiTab (const Riff&, const AsciiOptions& = {});`

Format:
- Kopf: Zeile 1 `# <title> | <bpm> BPM | Tuning <tuningText>`, Zeile 2 leer.
- Ein System besteht aus Zeilen der Form `LL|<Zellen>|<Zellen>|`: zwei Zeichen Beschriftung, dann je Takt die Zellen und ein `|`.
- Zeilen eines Systems von oben nach unten: `PM` (nur wenn im System ein PalmMute vorkommt), `> ` (nur wenn ein Accent vorkommt), je Saite von der höchsten zur tiefsten mit dem Notennamen der Leersaite ohne Oktave, linksbündig auf zwei Zeichen (`E `, `F#`), zuletzt die Rhythmuszeile mit zwei Leerzeichen als Beschriftung.
- Zellen: Je Takt eine Zelle je Schritt des Taktrasters. Taktraster g = `analysisGrid` aus allen Anschlägen und Dauern des Takts und dem Schlag; ist g ein Vielfaches von 240, gilt 240 (ein 4/4-Takt hat dann 16 Zellen, ein Takt mit Triolenachteln 12). Zellbreite 2 Zeichen; enthält das System einen Bund >= 10 oder ein Technikzeichen, 3 Zeichen. Leere Zelle: `-` in voller Breite.
- Saitenzeile am Schritt eines Ereignisses: Bund als Zahl, mit `-` aufgefüllt. Davor steht bei 3 Zeichen Breite das Technikzeichen: `h` HammerOn, `p` PullOff, `/` SlideIn, `t` Tap; dahinter statt eines `-`: `b` Bend, `*` Pinch. Dead: `x` statt der Zahl. Ereignis ohne Noten: `x` auf der tiefsten Saite.
- `PM`-Zeile: `M` am Schritt eines Ereignisses mit PalmMute. `> `-Zeile: `>` am Schritt eines Ereignisses mit Accent. Rhythmuszeile: am Schritt jedes Ereignisses der Buchstabe seines ersten Zeichens aus `spell`: `W`, `H`, `Q`, `E`, `S`, `T` für 1, 2, 4, 8, 16, 32; danach `.` bei Punktierung, `3` bei Triole (ersetzt ein `-`).
- Ein System nimmt so viele Takte auf, wie in `maxWidth` passen, mindestens einen. Zwischen Systemen eine Leerzeile. Zeilenende `\n`.

Verbindliches Beispiel (Gallop viermal auf der tiefen E-Saite, alles gedämpft, Titel `demo`, 180 BPM):

```
# demo | 180 BPM | Tuning E2 A2 D3 G3 B3 E4

PM|M---M-M-M---M-M-M---M-M-M---M-M-|
E |--------------------------------|
B |--------------------------------|
G |--------------------------------|
D |--------------------------------|
A |--------------------------------|
E |0---0-0-0---0-0-0---0-0-0---0-0-|
  |E---S-S-E---S-S-E---S-S-E---S-S-|
```

- [ ] **Schritt 1: Tests schreiben** (Tag `[ascii]`): das Beispiel oben Zeichen für Zeichen; ein Powerchord auf Saiten A und D zeigt `2-` und `4-` in derselben Spalte; ein Bund 12 schaltet das System auf 3 Zeichen Breite und alle Zeilen des Systems bleiben gleich lang; 8 Saiten ergeben 8 Saitenzeilen mit `F#` unten; ein Takt mit Triolenachteln hat 12 Zellen; 8 Takte mit `maxWidth = 100` ergeben mehrere Systeme und keine Zeile über 100 Zeichen; in jedem System sind alle Zeilen gleich lang (Seeds 1..50 je Preset); Golden-Dateien `tests/golden/ascii/<preset>-coupled-seed1.txt` für die drei Presets.
- [ ] **Schritt 2: Rot prüfen.** **Schritt 3: Implementieren.** **Schritt 4: Golden-Dateien erzeugen und lesen** (Sichtprüfung: Spalten fluchten, Bünde stimmen mit der RiffText-Golden-Datei überein). **Schritt 5: Grün prüfen** mit `TEST-CORE "[ascii]"`.
- [ ] **Schritt 6: Commit.** `git commit -m "Add ASCII tab export"`

---

### P5.4 [Sonnet]: MusicXML mit TAB

**Files:** Create `core/include/riffcore/MusicXml.h`, `core/src/MusicXml.cpp`. Test `tests/core/MusicXmlTests.cpp`, `tests/app/MusicXmlParseTests.cpp`.

**Interfaces:**
- Consumes: `Riff`, `spell`, `typeName`.
- Produces: `struct MusicXmlOptions { std::string title = "Riff"; int repeats = 1; };` und `std::string toMusicXml (const Riff&, const MusicXmlOptions& = {});`

- [ ] **Schritt 1: Prüfschritt.** Die W3C-Spezifikation MusicXML 4.0 aufrufen (erwartet unter `https://www.w3.org/2021/06/musicxml40/`; ist die Adresse anders, die offizielle W3C-Seite suchen). Für jedes unten genannte Element Name, Reihenfolge der Kindelemente und erlaubte Werte bestätigen: `score-partwise`, `part-list`, `attributes`, `divisions`, `time`, `clef`, `staff-details`, `staff-tuning`, `note`, `chord`, `rest`, `pitch`, `duration`, `tie`, `type`, `dot`, `time-modification`, `notations`, `tied`, `technical` mit `string`, `fret`, `hammer-on`, `pull-off`, `bend`, `tap`, `harmonic`; `articulations` mit `accent`, `staccato`; `slide`; `play` mit `mute`; `direction` mit `metronome` und `words`; `barline` mit `repeat`. Weicht die Spezifikation ab, gilt sie.
- [ ] **Schritt 2: Aufbau festlegen wie folgt und Tests schreiben.**

  - Kopf: XML-Deklaration, `<score-partwise version="4.0">`, `<work><work-title>`, `<part-list>` mit einem `<score-part id="P1">` und `<part-name>Guitar</part-name>`.
  - Erster Takt: `<attributes>` mit `<divisions>960</divisions>`, `<key><fifths>0</fifths></key>`, `<time>`, `<clef><sign>TAB</sign><line>5</line></clef>`, `<staff-details>` mit `<staff-lines>` = Saitenzahl und je Saite `<staff-tuning line="n">` (Linie 1 = tiefste Saite) mit `<tuning-step>`, bei Bedarf `<tuning-alter>`, `<tuning-octave>`. Dazu `<direction>` mit `<metronome>` (Viertel = BPM) und `<sound tempo="...">`.
  - Bei Taktwechsel neue `<attributes>` mit `<time>`.
  - Je Zeichen aus `spell` eine `<note>`. Pause: `<rest/>`. Akkordtöne ab dem zweiten mit `<chord/>`. `<pitch>` aus `midi` mit Kreuzen (`<step>`, `<alter>`, `<octave>`; Oktave = `midi / 12 - 1`). `<duration>` in Ticks, `<voice>1</voice>`, `<type>`, `<dot/>`, bei Triolen `<time-modification>` 3 zu 2. Bindebögen als `<tie>` und `<tied>`.
  - `<notations><technical>` mit `<string>` (1 = höchste Saite) und `<fret>`. Technik nur am ersten Zeichen eines Ereignisses: HammerOn, PullOff, Tap, Bend (`<bend-alter>1</bend-alter>`), Pinch als künstliches Flageolett, SlideIn als `<slide>` vom vorigen Ton. Accent und Staccato in `<articulations>`.
  - PalmMute: `<play><mute>palm</mute></play>` an der Note und beim ersten Ton einer gedämpften Folge eine `<direction>` mit `<words>P.M.</words>`.
  - Dead: Notenkopf `x`.
  - Ereignis ohne Noten: Ton der tiefsten Leersaite mit Notenkopf `x`.
  - Bei `repeats > 1`: Wiederholungszeichen am ersten und letzten Takt mit `times`.
  - Sonderzeichen im Titel werden maskiert.

  Tests Kern (Tag `[musicxml]`), per Textsuche: Gallop-Takt ergibt genau einen `<measure`, 12 `<note>`, `<divisions>960</divisions>`, `<sign>TAB</sign>`, 6 `<staff-tuning`, erste Note `<string>6</string>` und `<fret>0</fret>`, `<mute>palm</mute>` zwölfmal; Powerchord enthält genau ein `<chord/>`; eine Note über die Taktgrenze enthält `<tie type="start"/>` und `<tie type="stop"/>`; 7 Saiten ergeben `<staff-lines>7</staff-lines>`; Titel `A & B` erscheint als `A &amp; B`; Taktwechsel 4/4 nach 7/8 ergibt zwei `<time>`; je Takt ist die Summe der `<duration>`-Werte ohne Akkordtöne die Taktlänge (Seeds 1..50 je Preset).
  Test App (Tag `[app][musicxml]`): Prüfschritt: in `build/_deps/juce-src/modules/juce_core/xml` die Funktion zum Parsen eines XML-Texts nachsehen (`juce::parseXML` oder `juce::XmlDocument`). Für die drei Golden-Riffs `coupled-seed1` parst die Ausgabe fehlerfrei, das Wurzelelement heißt `score-partwise`, die Zahl der `measure`-Elemente ist die Taktzahl.

- [ ] **Schritt 3: Rot prüfen.** **Schritt 4: Implementieren.** **Schritt 5: Grün prüfen** mit `TEST-CORE "[musicxml]"` und `TEST-APP "[musicxml]"`.
- [ ] **Schritt 6: Commit.** `git commit -m "Add MusicXML export with tablature"`

---

### P5.5 [Sonnet]: MIDI-Datei

**Files:** Create `app/src/export/MidiFileWriter.h`, `app/src/export/MidiFileWriter.cpp`. Test `tests/app/MidiFileWriterTests.cpp`.

**Interfaces:**
- Consumes: `riff::Performance`, `riff::gmDrumNote`.
- Produces:

```cpp
namespace riffapp {
struct MidiExportOptions { bool includeDrums = true; int guitarChannel = 1; int guitarProgram = 30; };   // GM 31 Distortion Guitar, zero-based (DEF)
juce::MidiFile buildMidiFile (const riff::Performance&, const MidiExportOptions& = {});
bool writeMidiFile (const riff::Performance&, const juce::File& target, const MidiExportOptions&, juce::String& error);
juce::File writeTempMidi (const riff::Performance&, const juce::String& baseName, const MidiExportOptions& = {});
}
```

- [ ] **Schritt 1: Prüfschritt.** In `build/_deps/juce-src/modules/juce_audio_basics/midi` die Header `juce_MidiFile.h`, `juce_MidiMessageSequence.h`, `juce_MidiMessage.h` lesen: Setzen der Ticks je Viertel, Hinzufügen einer Spur, Schreiben und Lesen einer Datei, Erzeugen von Tempo-, Taktart-, Spurnamen-, Programmwechsel-, Note-An- und Note-Aus-Nachrichten. Die Signaturen aus den Headern verwenden.
- [ ] **Schritt 2: Tests schreiben** (Tag `[app][midi]`), Datei schreiben und wieder lesen: Format 1 mit 3 Spuren (ohne Drums 2); Auflösung 960; Spur 0 enthält ein Tempo-Ereignis mit `60000000 / bpm` Mikrosekunden und je Taktartwechsel ein Taktart-Ereignis am Taktanfang; Spur 1 hat je `PerfNote` ein Note-An und ein Note-Aus auf Kanal 1 mit den Ticks und Stärken der Zeitliste und beginnt mit dem Programmwechsel; Spur 2 liegt auf Kanal 10 mit den Noten 36/38/42/49; jedes Note-An hat ein späteres Note-Aus; Spurnamen „Guitar“ und „Drum Guide“; `writeMidiFile` in einen nicht vorhandenen Ordner liefert `false` mit Fehlertext; `writeTempMidi` legt eine Datei `<baseName>.mid` im Temp-Ordner unter `riff-forge` an und überschreibt eine vorhandene.
- [ ] **Schritt 3: Rot prüfen.** **Schritt 4: Implementieren.** Schlagzeugnoten erhalten eine feste Länge von 60 Ticks. **Schritt 5: Grün prüfen** mit `TEST-APP "[midi]"`.
- [ ] **Schritt 6: Commit.** `git commit -m "Add MIDI file export with separate guitar and drum tracks"`

---

### P5.6 [Sonnet]: Exporte im Konsolenprogramm, Beispieldateien, Fremdprüfung

**Files:** Modify `tools/riffcli/Main.cpp`. Create `tests/app/ExportSamplesTests.cpp`. Modify `README.md`.

**Interfaces:**
- Produces: `riffcli gen ... [--out-ascii <datei>] [--out-xml <datei>] [--out-rifftext <datei>]`. Test mit Tag `[samples]`, der für die drei Presets (Seed 1, `Coupled`) nach `build/samples/` schreibt: `<preset>.mid`, `<preset>.musicxml`, `<preset>.txt`.

- [ ] **Schritt 1: Test schreiben** (Tag `[app][samples]`): Nach dem Lauf existieren die 9 Dateien und sind nicht leer. Ein Kern-Test (Tag `[cli]`) ruft `riffcli gen --preset presets/genres/thrash.json --seed 1 --out-ascii <temp>` auf (Pfad der EXE als Compile-Definition `RIFFCLI_EXE`) und vergleicht die Datei mit `toAsciiTab`.
- [ ] **Schritt 2: Rot prüfen.** **Schritt 3: Implementieren.** **Schritt 4: Grün prüfen** mit `TEST-ALL`.
- [ ] **Schritt 5: Freigabe einholen.** Der Koordinator fragt den Nutzer, ob MuseScore (kostenlos, offizielle Quelle, Installation per `winget` oder von musescore.org) für die Prüfung installiert werden darf. Ohne Zustimmung entfällt Schritt 6 und der Phasenbericht nennt „MusicXML nur strukturell geprüft“.
- [ ] **Schritt 6: Fremdprüfung (nur mit Zustimmung).** `build/samples/thrash.musicxml`, `slam.musicxml`, `djent.musicxml` in MuseScore öffnen. Erwartet: Datei lädt ohne Fehlermeldung, ein TAB-System mit richtiger Saitenzahl, Bünde wie in der `.txt`-Datei, Taktarten und Tempo stimmen, Palm-Mute sichtbar oder in den Noteneigenschaften gesetzt. Abweichungen werden im Exporter behoben (Test ergänzen) oder, wenn sie am Importprogramm liegen, im Phasenbericht genannt.
- [ ] **Schritt 7: README.** Abschnitt „Exporte“ in drei Sätzen: welche Formate, was die MIDI-Spuren enthalten, dass Palm-Mute und Akzent in MIDI als Anschlagstärke erscheinen.
- [ ] **Schritt 8: Commit und Push.** `git commit -m "Add export options to riffcli and sample export files"`, danach Git-Ablauf Schritt 3.
