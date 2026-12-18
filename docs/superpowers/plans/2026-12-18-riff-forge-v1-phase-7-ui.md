# Phase 7: Oberfläche und Abnahme

Teil von `2026-12-18-riff-forge-v1.md`. Dort stehen Global Constraints, Quellen, Kurzbefehle und Git-Ablauf.

**Branch:** `phase-7-ui`
**Ergebnis:** Die fertige App: Riffs erzeugen, sperren, variieren, anhören, erklären lassen, messen, speichern und exportieren. Die Oberfläche ist vom Nutzer als Skizze freigegeben und mit Impeccable geprüft.

Gemeinsame Festlegungen:
- Alle sichtbaren Texte Deutsch. Fachbegriffe wie im Design: Rhythmus, Töne, Takt, Sperren, Neu erzeugen, Variation, Erklärung, Messwerte.
- Die Oberfläche ruft nur `Session` auf, nie direkt den Generator. `Session` ist ohne Fenster testbar.
- Erzeugen läuft im Nachrichten-Thread (Dauer im Millisekundenbereich). Dauert ein Aufruf in einem Test länger als 200 ms, wird das im Phasenbericht genannt.
- Jede Aufgabe mit sichtbarer Änderung endet mit einem Bildschirmfoto über den Test `[screenshot]` (P7.4), das der Ausführende ansieht.
- Vor P7.3 muss P7.1 vom Nutzer freigegeben sein. P7.2 darf parallel zur Freigabe laufen.

---

### P7.1 [Opus]: UI-Skizze und Freigabe durch den Nutzer

**Files:** Create `docs/ui/2026-12-18-ui-sketch.md`, `docs/ui/ui-sketch.svg`.

Kein Code. Die Skizze zeigt die Aufteilung, bevor gebaut wird (Vorgabe des Nutzers).

Ausgangsvorschlag, den die Skizze ausarbeitet:

```
+--------------------------------------------------------------------------------------------------+
| Preset [Thrash v]  Modus (Rhythmus | Töne | Gekoppelt)   Seed Rhythmus [  1] Seed Töne [  1]     |
| [Neu erzeugen]  [x] Rhythmus sperren  [x] Töne sperren      |<  >  []  Loop  BPM [180]  Metronom |
+----------------------+----------------------------------------------------+----------------------+
| Parameter            | TAB mit Rhythmus-Notation                          | Erklärung | Messwerte|
|  > Global            |  A              A'                                 |                      |
|  > Rhythmus          |  |Takt 1 (neu)|Takt 2 (neu)|Takt 3 ...             |  Regel, Quelle       |
|  > Tonhöhe           |  e|----------------|----------------|              |  ...                 |
|  > Technik           |  ...                                               |                      |
|  > Form              |  E|0---0-0-0---0-0-|...                            |  Messwert | Ziel     |
|  > Spielbarkeit      |    Rhythmus-Hälse, P.M., Akzente, Anschlag         |  Balken mit Bereich  |
|  jeder Wert mit      |                                                    |                      |
|  Quellen-Kennzeichen |                                                    |                      |
+----------------------+----------------------------------------------------+----------------------+
| Variation [Operator v] [Slot v] [Anwenden]   Rückgängig  Wiederholen   Export v  [MIDI ziehen]    |
| Hinweiszeile (Meldungen, Spielbarkeits-Warnungen, Audiogerät)                                    |
+--------------------------------------------------------------------------------------------------+
```

Die Skizze enthält:
1. Das Drahtmodell als SVG (Kästen und Beschriftungen, 1280 x 800) und als Textbild im Markdown.
2. Eine Liste aller Bedienelemente mit deutscher Beschriftung und einem Satz, was sie tun. Fachbegriffe werden beim ersten Auftreten in einem Satz erklärt (der Nutzer hat wenig Software-Erfahrung).
3. Die Zustände: Start ohne Riff, Modus „nur Rhythmus“ (TAB zeigt Anschläge ohne Tonhöhe), Polymeter (Taktknöpfe gesperrt, Zyklusanfänge markiert), kein Audiogerät, Datei von anderem Engine-Stand, Spielbarkeits-Warnung.
4. Wie Sperren und Neu-Erzeugen zusammenwirken, als drei Beispielabläufe: Rhythmus behalten und Töne neu; Töne behalten und Rhythmus neu; nur Takt 3 neu.
5. Wie die Quelle eines Parameterwerts erscheint (Kennzeichen je Wert: Quellenkürzel, „Praxis-Default“ oder „aus Referenz-Riffs“, mit Tooltip).
6. Tastenkürzel: Leertaste Start/Stopp, Strg+G Neu erzeugen, Strg+Z/Strg+Y, Strg+S, Strg+O, Strg+E Export; in der TAB-Ansicht M Palm-Mute, A Akzent, Entf Pause, Pfeil hoch/runter Ton verschieben.
7. Höchstens drei offene Gestaltungsfragen an den Nutzer, jede mit Empfehlung und einem Satz Begründung (zum Beispiel: Parameter links dauerhaft sichtbar oder einklappbar).

- [ ] **Schritt 1: Skizze schreiben und SVG zeichnen.**
- [ ] **Schritt 2: Selbstprüfung.** Jede Funktion aus dem Design, Abschnitt „Ziele“, hat ein Bedienelement in der Liste (drei Modi, Sperren, Neu-Erzeugen je Teil und je Takt, Variationen, alle Parametergruppen, Wiedergabe mit Metronom/Loop/Tempo, Export der vier Wege, Erklärung, Messwerte, Projekt öffnen/speichern, Audio-Einstellungen, Presets neu laden).
- [ ] **Schritt 3: Commit.** `git commit -m "Add UI sketch for user approval"`
- [ ] **Schritt 4: Freigabe.** Aufgabe endet mit der Meldung an den Koordinator: „UI-Skizze liegt in `docs/ui/2026-12-18-ui-sketch.md`. Bitte dem Nutzer zeigen und Freigabe oder Änderungen einholen.“ Änderungswünsche werden in die Skizze eingearbeitet und erneut vorgelegt. Die Aufgaben P7.3 bis P7.8 folgen der freigegebenen Skizze; weicht sie vom Ausgangsvorschlag ab, gilt die Skizze.

---

### P7.2 [Opus]: Sitzungszustand `Session`

**Files:** Create `app/src/state/Session.h`, `app/src/state/Session.cpp`. Test `tests/app/SessionTests.cpp`.

**Interfaces:**
- Consumes: `riff::generate`, `regenerate`, `applyVariation`, `applyEdits`, `replay`, `appendStep`, `loadPreset`, `loadSources`, `ProjectFile`, `buildPerformance`, `sameMusic`.
- Produces:

```cpp
namespace riffapp {
class Session {
public:
    enum Change : unsigned { RiffChanged = 1, ParamsChanged = 2, PresetsChanged = 4, NoticeChanged = 8, DirtyChanged = 16 };
    struct Listener { virtual ~Listener() = default; virtual void sessionChanged (unsigned changes) = 0; };
    explicit Session (std::function<std::uint64_t()> seedSource);

    std::vector<riff::LoadError> loadPresets (const std::filesystem::path& presetsDir);
    std::vector<std::string> presetIds() const;
    const riff::Preset* preset() const;
    const riff::SourceRegistry& sources() const;
    bool selectPreset (std::string_view id);

    const riff::Recipe& recipe() const;
    const riff::Request& request() const;          // request after all steps
    const riff::Result& result() const;
    bool hasRiff() const;  bool legacyRiff() const;

    void setMode (riff::Mode);
    bool setParam (std::string_view path, const riff::Json& value);
    void setSeeds (std::uint64_t rhythm, std::uint64_t pitch);
    void setLocks (bool rhythm, bool pitch);  bool rhythmLocked() const;  bool pitchLocked() const;

    bool canRegenerate() const;    void regenerate();
    bool canRegenerateBar() const; void regenerateBar (int bar);
    void applyVariation (riff::Op, int slot);
    void edit (riff::EditStep);
    int editsAtRisk() const;

    bool canUndo() const; bool canRedo() const; void undo(); void redo();

    riff::ProjectFile toProject() const;
    std::vector<std::string> loadProject (const riff::ProjectFile&);
    bool dirty() const; void markSaved();
    std::string notice() const;

    std::shared_ptr<const riff::Performance> playbackPerformance() const;   // one pass, for looping
    riff::Performance exportPerformance() const;                            // global.repeats passes

    void addListener (Listener*); void removeListener (Listener*);
};
}
```

Regeln:
- Zustand = `Recipe` + Preset-ID + Sperren. `result()` ist immer `replay (recipe)`.
- `selectPreset`: `base.params = preset.defaults`, Schritte leer, Seeds aus `seedSource`, erzeugen.
- `regenerate`: ohne Riff oder ohne Sperren: Schritt „alles neu“ mit einem Seed aus `seedSource`. Mit Sperre: `RegenStep` mit dem Bereich der nicht gesperrten Teile. Beide gesperrt: `canRegenerate()` ist falsch.
- `regenerateBar`: `RegenStep` für den Takt mit dem Bereich der nicht gesperrten Teile; bei Polymeter ist `canRegenerateBar()` falsch.
- `setParam`: setzt den Wert in `base.params` über den JSON-Pfad, danach `sanitize`; die Schritte bleiben und werden neu abgespielt. Übersprungene Schritte erscheinen in `notice()`. Ein unbekannter Pfad oder falscher Typ ändert nichts und liefert `false`.
- `setSeeds` und `setMode` ändern `base`; die Schritte werden verworfen (der Ausgangspunkt ist ein anderer).
- Jede ändernde Methode legt vorher einen Rückgängig-Stand an (höchstens 100).
- `loadPresets`: liest `sources.json` und alle `genres/*.json`. Fehlerhafte Dateien werden übersprungen und gemeldet; gültige bleiben nutzbar. Ist keine Datei gültig, bleibt die bisherige Liste bestehen (Review Focus 4).
- `loadProject`: unbekannte Preset-ID: nichts ändert sich, Hinweis. Sonst `replay`. Stimmt `engineVersion` nicht oder weicht das Ergebnis vom gespeicherten Riff ab (`sameMusic`), wird das gespeicherte Riff gezeigt, `legacyRiff()` ist wahr, alle Änderungen außer `regenerate` (alles neu) sind gesperrt, und der Hinweis lautet: „Diese Datei stammt von einem anderen Programmstand. Angezeigt wird das gespeicherte Riff. Neu erzeugen ersetzt es.“
- Benachrichtigung der Zuhörer nach jeder Änderung mit den passenden Kennzeichen.

- [ ] **Schritt 1: Tests schreiben** (Tag `[app][session]`), `seedSource` als Zähler: nach `loadPresets` auf `RIFF_PRESETS_DIR` sind `thrash`, `slam`, `djent` vorhanden; `selectPreset ("thrash")` ergibt ein Riff und `request().params.global.bpm == 180`; `regenerate` ohne Sperre ändert das Riff; mit `setLocks (true, false)` bleiben Anschläge und Dauern gleich; mit `setLocks (false, true)` bleibt die Tonfolge je Takt gleich; beide gesperrt: `canRegenerate()` falsch; `regenerateBar (2)` lässt die anderen Takte gleich; `undo` nach drei Aktionen stellt jeden Zwischenstand her, `redo` ebenso; `setParam ("global.bpm", 200)` behält die Schritte und setzt das Tempo; `setParam ("global.gibtsnicht", 1)` liefert `false` und ändert nichts; `setParam ("global.bpm", 99999)` ergibt 400; `edit` und danach `editsAtRisk() == 1`; `loadProject (toProject())` ergibt denselben Zustand und `legacyRiff()` falsch; ein Projekt mit `engineVersion + 1` zeigt das gespeicherte Riff mit `legacyRiff()` wahr; ein Projekt mit unbekanntem Preset ändert nichts und setzt einen Hinweis; `loadPresets` auf einen Ordner mit einer gültigen und einer kaputten Datei liefert einen Fehler und ein Preset; `loadPresets` auf einen leeren Ordner behält die bisherigen Presets; Zuhörer erhalten `RiffChanged` bei `regenerate`; `playbackPerformance()->repeats == 1`, `exportPerformance().repeats == global.repeats`.
- [ ] **Schritt 2: Rot prüfen.** **Schritt 3: Implementieren.** **Schritt 4: Grün prüfen** mit `TEST-APP "[session]"`.
- [ ] **Schritt 5: Commit.** `git commit -m "Add session state with locks, undo and project handling"`

---

### P7.3 [Sonnet]: Parametertabelle, Erklärungstexte, Einstellungen

**Files:** Create `app/src/state/ParamTable.h/.cpp`, `app/src/state/ExplainText.h/.cpp`, `app/src/state/Settings.h/.cpp`. Test `tests/app/ParamTableTests.cpp`, `tests/app/ExplainTextTests.cpp`, `tests/app/SettingsTests.cpp`.

**Interfaces (Produces):**

```cpp
namespace riffapp {
enum class ParamKind { Int, Bool, Choice, Text, IntList, Tuning, TimeSigList, OpList, Weights };
struct ParamDesc { std::string path; juce::String label; juce::String group; ParamKind kind = ParamKind::Int;
                   int min = 0; int max = 0; juce::StringArray choices; juce::String unit; juce::String help; };
const std::vector<ParamDesc>& paramTable();
const ParamDesc* findParam (std::string_view path);
juce::String sourceBadge (const riff::Preset&, std::string_view path);                     // "Garza 2021", "Praxis-Default", "aus Referenz-Riffs"
juce::String sourceTooltip (const riff::Preset&, const riff::SourceRegistry&, std::string_view path);

juce::String explainText (const riff::ExplainEntry&, const riff::SourceRegistry&);
const std::vector<std::string>& knownRuleIds();

struct AppSettings { juce::String audioStateXml; juce::String lastPreset; juce::String lastFolder; juce::String windowState;
                     float guitarLevel = 0.8f, drumLevel = 0.6f, clickLevel = 0.5f, masterLevel = 0.8f;
                     float drive = 0.6f, tone = 0.5f; bool metronome = false; bool loop = true; };
AppSettings loadSettings (const juce::File&);
bool saveSettings (const AppSettings&, const juce::File&);
juce::File defaultSettingsFile();          // user application data folder, sub-folder "riff-forge"
}
```

Regeln:
- `paramTable` hat für jeden Pfad aus `riff::flatten (riff::toJson (riff::Params{}))` genau einen Eintrag, außer `global.presetId`. Gruppen in dieser Reihenfolge: „Global“, „Rhythmus“, „Tonhöhe“, „Technik“, „Form“, „Spielbarkeit“. `label` und `help` Deutsch; `help` erklärt den Parameter in einem Satz ohne Fachjargon. Grenzen wie in `validate` (P1.3). `choices` sind die deutschen Namen der Aufzählungswerte in Reihenfolge der Enumeratoren.
- `sourceBadge`: Kurzname der Quelle aus dem Register, `PRAXIS` als „Praxis-Default“, `PRAXIS-REF` als „aus Referenz-Riffs“, `DEF` als „Definition“. `sourceTooltip`: vollständige Quellenangabe mit URL, dazu `basis` („Regel belegt durch …“) und `note`, falls vorhanden.
- `explainText`: ein deutscher Satz je `ruleId` mit eingesetzten `args`, am Ende „(Quelle: …)“ mit dem Kurznamen. Unbekannte `ruleId`: `ruleId` und `args` als Text. `knownRuleIds` nennt alle `ruleId`, für die ein eigener Satz existiert. Beispiel: `rhythm.cell` mit `cell = gallop`, Quelle S-PG-THRASH ergibt „Rhythmuszelle „gallop“ gewählt (Quelle: Premier Guitar, Thrash-Rhythmen).“
- `Settings`: Prüfschritt: `juce::PropertiesFile` in `build/_deps/juce-src/modules/juce_data_structures` nachlesen. Fehlt die Datei oder ist sie kaputt, gelten die Defaults. In den Einstellungen stehen keine Projektinhalte.

- [ ] **Schritt 1: Tests schreiben.** Tag `[app][paramtable]`: die Menge der Pfade der Tabelle gleicht der Menge aus `flatten` ohne `global.presetId` (dieser Test sichert „voll anpassbar“); jede Beschriftung und jeder Hilfetext ist nicht leer; keine Beschriftung kommt in derselben Gruppe doppelt vor; jede `Choice` hat so viele Einträge wie der Enumerator Werte; `sourceBadge` für `global.bpm` im Thrash-Preset ist „Praxis-Default“. Tag `[app][explain]`: jede `ruleId`, die bei den drei Presets über Seeds 1..100 in allen Modi sowie in je 20 Rezepten mit Regen-, Variations- und Bearbeitungsschritten vorkommt, steht in `knownRuleIds`; jeder Satz endet mit einer Quellenangabe; eine unbekannte `ruleId` ergibt einen nicht leeren Text. Tag `[app][settings]`: Speichern und Laden ergibt dieselben Werte; fehlende Datei ergibt Defaults; Datei mit Unsinn ergibt Defaults ohne Absturz.
- [ ] **Schritt 2: Rot prüfen.** **Schritt 3: Implementieren.** **Schritt 4: Grün prüfen** mit `TEST-APP "[paramtable],[explain],[settings]"`.
- [ ] **Schritt 5: Commit.** `git commit -m "Add parameter table, German explanation texts and settings"`

---

### P7.4 [Sonnet]: Fensteraufbau, Erscheinungsbild, Kopfleiste und Wiedergabe

**Files:** Create `app/src/ui/Look.h/.cpp`, `app/src/ui/MainComponent.h/.cpp`, `app/src/ui/TopBar.h/.cpp`. Modify `app/src/MainWindow.cpp`, `app/src/Main.cpp`, `CMakeLists.txt` (Presets neben die EXE kopieren). Test `tests/app/MainComponentTests.cpp`, `tests/app/ScreenshotTests.cpp`.

**Interfaces:**
- Consumes: `Session`, `AudioEngine`, `AppSettings`.
- Produces: `riffapp::MainComponent (Session&, AudioEngine&, AppSettings&)` mit den Bereichen der freigegebenen Skizze (Platzhalter für die Bereiche aus P7.5 bis P7.8); `riffapp::Look : juce::LookAndFeel_V4`; `riffapp::TopBar`; Testhilfe `juce::Image snapshot (juce::Component&, int width, int height)`.

Vorgaben:
- `Main.cpp` baut auf: Einstellungen laden, `Session` mit einem Seed-Geber aus der Systemzeit beim Start und einem Zähler, Presets aus dem Ordner `presets` neben der EXE laden, `AudioEngine::initialise`, letztes Preset wählen (sonst das erste). Beim Beenden Einstellungen speichern. CMake kopiert `presets/` nach dem Bauen neben die EXE.
- `Look`: ein dunkles, ruhiges Erscheinungsbild mit einer Akzentfarbe, einer Schriftfamilie des Systems, festen Abständen (Raster 4 px) und sichtbarem Tastaturfokus. Farben und Abstände als benannte Konstanten an einer Stelle. Die genaue Gestaltung folgt der Skizze und wird in P7.9 geprüft.
- `TopBar`: Preset-Auswahl, Modus (drei Schalter, genau einer aktiv), zwei Seed-Felder (Ganzzahl, Eingabe mit Enter), „Neu erzeugen“, zwei Sperrschalter, Start/Stopp, Zurück zum Anfang, Loop, BPM-Feld (30–400), Metronom, Lautstärkeregler Gesamt. Jede Aktion ruft genau eine `Session`- oder `Sequencer`-Methode. Nach jeder `RiffChanged`-Meldung erhält der Sequencer `playbackPerformance()`; ein Timer ruft `collectGarbage`.
- Zustände: `canRegenerate()` falsch schaltet „Neu erzeugen“ ab; `hasDevice()` falsch schaltet die Wiedergabeknöpfe ab und zeigt die Meldung aus P6.5 in der Hinweiszeile.
- Der vorläufige Knopf aus P6.5 entfällt.
- **Version 1: ein einziges, schlichtes neutrales Design** (Grundpalette der Skizze, Systemschriften, keine Texturen). `Look` kapselt alle Farben, Schriften und Formen an einer Stelle, damit Genre-Designs später ohne Umbau dazukommen. Die beiden folgenden Punkte sind **auf die letzte Phase nach Version 1 verschoben** (Entscheidung des Nutzers, 18.12.2026) und werden jetzt nicht gebaut:
- (Später) Genre-Designs (Skizze, Abschnitt 8): `Look` lädt ein Theme aus `presets/themes/<themeId>.json` (Palette, Schriften, Textur, Form-Tokens) und baut daraus je Theme ein `LookAndFeel` (Farben, Schriften, Eckenradius, Knopf-, Regler- und Trennerform, Icon-Strich, prozedurale Textur über `juce::Graphics`). Das Design wechselt mit `selectPreset`; `AppSettings` bekommt `themeOverride` (leer = automatisch), in „Audio“ unter „Darstellung“ wählbar. Gebündelte Schriften als OFL-Dateien in `app/resources/fonts/` mit Lizenztexten; Schriften ohne geprüfte Lizenz entfallen, Ersatz aus der Skizze. Fehlende oder kaputte Theme-Datei: Theme `thrash`, Hinweis in der Hinweiszeile.
- (Später) Tests zu Themes (Tag `[app][look]`): jedes Theme lädt; jedes Paar Text/Fläche, Akzent/Fläche, Text-auf-Akzent und Warnung/Fläche hat mindestens 4,5 : 1; `bounds` aller Bedienelemente der `MainComponent` sind in allen Themes gleich (Aufbau-Test); Wechsel von Preset ändert das Theme, festgehaltenes Theme bleibt; `themeOverride` übersteht Speichern und Laden; Bildschirmfotos je Theme in `[screenshot]`.

- [ ] **Schritt 1: Prüfschritt.** In `build/_deps/juce-src/modules/juce_gui_basics` nachlesen, wie ein Bild einer Komponente erzeugt wird (`createComponentSnapshot`) und wie ein PNG geschrieben wird (`juce::PNGImageFormat`).
- [ ] **Schritt 2: Tests schreiben.** Tag `[app][main]`: `MainComponent` lässt sich mit einer `Session` ohne Audiogerät erzeugen; Klick auf „Neu erzeugen“ (über `triggerClick`) ändert `session.result()`; Wahl des Modus „Rhythmus“ setzt `request().mode`; Eingabe im BPM-Feld setzt `global.bpm` und das Tempo des Sequencers; beide Sperren an schaltet „Neu erzeugen“ ab; ohne Gerät sind die Wiedergabeknöpfe abgeschaltet. Tag `[app][screenshot]`: schreibt `build/screenshots/main-1280x800.png` und `main-1100x700.png` mit Preset Thrash, Seeds 1/1; die Dateien sind nicht leer und kein Bild ist einfarbig.
- [ ] **Schritt 3: Rot prüfen.** **Schritt 4: Implementieren.** **Schritt 5: Grün prüfen** mit `TEST-APP "[main],[screenshot]"`, Bildschirmfotos ansehen, App starten und einmal erzeugen und abspielen.
- [ ] **Schritt 6: Commit.** `git commit -m "Add main layout, look and feel, top bar and transport"`

---

### P7.5 [Sonnet]: Parameterbereich

**Files:** Create `app/src/ui/ParamPanel.h/.cpp`, `app/src/ui/ParamControls.h/.cpp`. Modify `app/src/ui/MainComponent.cpp`. Test `tests/app/ParamPanelTests.cpp`.

**Interfaces:**
- Consumes: `paramTable`, `sourceBadge`, `sourceTooltip`, `Session::setParam`.
- Produces: `riffapp::ParamPanel (Session&)`; `juce::Component* ParamPanel::controlFor (std::string_view path)`.

Vorgaben:
- Ein Abschnitt je Gruppe, einklappbar, in einem scrollbaren Bereich; ein Suchfeld filtert nach Beschriftung.
- Bedienelement je `ParamKind`: `Int` Zahlenfeld mit Schieberegler; `Bool` Schalter; `Choice` Auswahlliste; `Text` Auswahlliste, wenn es eine Tabelle gibt (Skala, Akkordform), sonst Textfeld; `IntList` Textfeld mit Komma-Liste; `Tuning` Textfeld mit Notennamen (tief nach hoch) plus Auswahl 6/7/8 Saiten Standard; `TimeSigList` Textfeld wie `4/4, 7/8`; `OpList` Mehrfachauswahl; `Weights` Reihe kleiner Zahlenfelder mit Intervallnamen (Prime, kleine Sekunde … große Septime).
- Neben jedem Wert das Quellen-Kennzeichen (`sourceBadge`), Tooltip `sourceTooltip`. Weicht der Wert vom Preset-Default ab, zeigt das Kennzeichen „geändert“ und ein Knopf setzt ihn zurück.
- Sonderwerte: bei `densityPermille` und `syncopationTarget` ein Schalter „von den Zellen bestimmt“ für -1; bei `rootMidi` „tiefste Leersaite“; bei `cellLength` „ein Takt“; bei `pitchCycleLength` „wie Rhythmuszyklus“; bei `positionFret` „automatisch“.
- `playability.level`: Wahl eines Niveaus setzt die fünf Grenzwerte auf `playabilityDefaults`; Ändern eines Grenzwerts setzt das Niveau auf „Eigene“.
- Ungültige Eingabe (kein gültiger Notenname, keine Zahl): Feld rot umrandet mit Text darunter, `setParam` wird nicht gerufen.
- Jede gültige Änderung ruft `Session::setParam` und das Riff aktualisiert sich. Nach `ParamsChanged` zeigen alle Felder den Stand der Sitzung.
- Knopf „Presets neu laden“ am Ende des Bereichs: `Session::loadPresets`; Fehler erscheinen mit Dateiname und Pfad in der Hinweiszeile.

- [ ] **Schritt 1: Tests schreiben** (Tag `[app][parampanel]`): für jeden Eintrag der Parametertabelle liefert `controlFor` ein Bedienelement; Ändern des Reglers für `pitch.pedalPermille` auf 900 setzt den Wert in der Sitzung; Eingabe `D2 A2 D3 G3 B3 E4` setzt die Stimmung; Eingabe `H2 X` lässt die Sitzung unverändert und zeigt einen Fehlertext; Wahl „Fortgeschritten“ setzt `maxSpan` auf 5; Ändern von `maxSpan` setzt das Niveau auf „Eigene“; nach `selectPreset ("slam")` zeigt das BPM-Feld 160; das Suchfeld „Pedal“ lässt nur Einträge mit „Pedal“ in der Beschriftung sichtbar; „zurücksetzen“ stellt den Preset-Wert her.
- [ ] **Schritt 2: Rot prüfen.** **Schritt 3: Implementieren.** **Schritt 4: Grün prüfen** mit `TEST-APP "[parampanel],[screenshot]"`, Bildschirmfoto ansehen.
- [ ] **Schritt 5: Commit.** `git commit -m "Add parameter panel with source badges"`

---

### P7.6 [Opus]: Anordnung der TAB-Ansicht

**Files:** Create `app/src/ui/TabLayout.h/.cpp`. Test `tests/app/TabLayoutTests.cpp`.

**Interfaces:**
- Consumes: `riff::Riff`, `riff::spell`, `riff::SlotPlan`.
- Produces:

```cpp
namespace riffapp {
struct TabMetrics { float stringGap = 14; float minGlyphGap = 16; float barPadding = 10; float systemGap = 46;
                    float headerHeight = 26; float rhythmHeight = 34; float leftMargin = 34; };
struct TabFret  { juce::Rectangle<float> bounds; int eventIndex = 0; int string = 0; juce::String text; };
struct TabStem  { float x = 0; int eventIndex = -1; int type = 4; int dots = 0; bool triplet = false; bool rest = false;
                  bool tieToNext = false; std::uint16_t artic = 0; riff::Stroke stroke = riff::Stroke::None; int beamGroup = -1; };
struct TabBar   { juce::Rectangle<float> bounds; juce::Rectangle<float> header; int barIndex = 0; juce::String sigText; bool showSig = false; };
struct TabSpan  { float x0 = 0, x1 = 0; };                               // palm mute brackets
struct TabSlot  { float x0 = 0, x1 = 0; juce::String label; };           // "A", "A'", "B"
struct TabMark  { float x = 0; };                                        // cycle starts
struct TabSystem { juce::Rectangle<float> bounds; std::vector<float> stringY; std::vector<TabBar> bars; std::vector<TabFret> frets;
                   std::vector<TabStem> stems; std::vector<TabSpan> palmMutes; std::vector<TabSlot> slots; std::vector<TabMark> cycleMarks;
                   riff::Tick startTick = 0, endTick = 0; };
struct TabLayoutResult { std::vector<TabSystem> systems; float totalHeight = 0; };
TabLayoutResult layoutTab (const riff::Riff&, std::span<const riff::SlotPlan>, std::span<const riff::Tick> cycleStarts,
                           float width, const TabMetrics& = {});
std::optional<juce::Point<float>> playheadAt (const TabLayoutResult&, riff::Tick);     // x and system top
int eventAt (const TabLayoutResult&, juce::Point<float>);                              // -1 if none
int barHeaderAt (const TabLayoutResult&, juce::Point<float>);                          // -1 if none
}
```

Regeln:
- Saitenlinien von der höchsten (oben) zur tiefsten Saite. Bundzahlen auf der Linie ihrer Saite, Akkordtöne in derselben Spalte.
- Innerhalb eines Takts wächst x mit der Zeit. Der Abstand zweier aufeinanderfolgender Zeichen ist mindestens `minGlyphGap` und wächst mit der Dauer (längere Noten bekommen mehr Platz, höchstens das Dreifache).
- Ein System nimmt so viele Takte auf, wie in die Breite passen, mindestens einen. Ist ein einzelner Takt breiter als die Breite, werden seine Abstände gleichmäßig gestaucht bis `minGlyphGap * 0,6`; reicht das nicht, ragt das System über (die Ansicht scrollt waagerecht).
- Rhythmuszeile unter den Saiten: ein Hals je Zeichen aus `spell`, Pausen als Pausenzeichen, Bindebögen. `beamGroup` fasst aufeinanderfolgende Achtel und kürzere innerhalb eines Schlags zusammen.
- Die Taktart steht im ersten Takt und bei jedem Wechsel. Slot-Beschriftungen über dem System; ein Slot über mehrere Systeme wird je System geschnitten. A' heißt `A'`.
- Ereignis ohne Noten: `x` auf der tiefsten Saite. Dead: `x` statt der Zahl.
- Palm-Mute-Klammern über zusammenhängende gedämpfte Ereignisse, je Takt geschnitten.
- `playheadAt` ist zwischen zwei Zeichen linear; außerhalb des Riffs `nullopt`.

- [ ] **Schritt 1: Tests schreiben** (Tag `[app][tablayout]`): Gallop-Takt bei Breite 900: ein System, 6 Saitenlinien, 12 Bundzahlen auf der untersten Linie, 12 Hälse, x streng steigend, Abstände >= `minGlyphGap`; Powerchord: zwei Bundzahlen mit gleicher x-Mitte auf benachbarten Linien; 8 Takte bei Breite 900: mehrere Systeme, kein System breiter als 900, `totalHeight` = unteres Ende des letzten Systems; 8 Saiten: 8 Linien; Taktwechsel: `showSig` am ersten und am gewechselten Takt; AAAB über 4 Takte: vier Slot-Beschriftungen `A`, `A`, `A`, `B`; Djent-Golden-Riff: 6 Zyklusmarken über alle Systeme; `playheadAt (0)` liegt auf dem ersten Zeichen, `playheadAt (length)` ist `nullopt`, x wächst monoton mit dem Tick innerhalb eines Systems; `eventAt` in der Mitte jeder Bundzahl liefert deren Ereignis; `barHeaderAt` im Kopf von Takt 2 liefert 2; Sechzehntel-Paar eines Gallops hat dieselbe `beamGroup`; für Seeds 1..50 je Preset und Breiten 600, 900, 1400: keine überlappenden Bundzahlen in einer Linie, alle Rechtecke innerhalb ihres Systems.
- [ ] **Schritt 2: Rot prüfen.** **Schritt 3: Implementieren.** **Schritt 4: Grün prüfen** mit `TEST-APP "[tablayout]"`.
- [ ] **Schritt 5: Commit.** `git commit -m "Add tablature layout with rhythm notation"`

---

### P7.7 [Sonnet]: TAB-Ansicht zeichnen und bedienen

**Files:** Create `app/src/ui/TabView.h/.cpp`. Modify `app/src/ui/MainComponent.cpp`. Test `tests/app/TabViewTests.cpp`.

**Interfaces:**
- Consumes: `layoutTab`, `playheadAt`, `eventAt`, `barHeaderAt`, `Session`, `Sequencer::positionTicks`.
- Produces: `riffapp::TabView (Session&, AudioEngine&)` mit `int selectedEvent() const` und `void selectEvent (int)`.

Vorgaben:
- Zeichnet das Ergebnis von `layoutTab` in einem scrollbaren Bereich: Linien, Bundzahlen mit hinterlegtem Grund, Taktstriche, Taktart, Hälse mit Fähnchen oder Balken, Punktierung, Triolen-3, Pausen, Bindebögen, „P.M.“-Klammern, Akzente `>`, Anschlagszeichen für Ab- und Aufschlag, Technikzeichen (H, P, Slide-Strich, Bend-Pfeil, Raute für Pinch, T), Slot-Beschriftungen, Zyklusmarken.
- Taktkopf: Taktnummer und ein Knopf „neu“ (ruft `regenerateBar`); abgeschaltet, wenn `canRegenerateBar()` falsch ist, mit Tooltip „Bei Polymeter nicht verfügbar, weil der Zyklus über Taktgrenzen läuft.“
- Klick auf eine Bundzahl wählt das Ereignis (sichtbarer Rahmen). Mit Auswahl: M `TogglePalmMute`, A `ToggleAccent`, Entf `MakeRest`, Pfeil hoch/runter `Transpose` +1/-1, Pfeil links/rechts wählt das Nachbarereignis.
- Vor einer Aktion, die Handbearbeitungen entfernen würde (`editsAtRisk() > 0` und es folgt Neu-Erzeugen oder eine Variation), fragt die App: „Dabei gehen N Handänderungen verloren. Fortfahren?“ Das gilt für alle Auslöser (Kopfleiste, Taktkopf, Variation); die Abfrage liegt in `MainComponent`.
- Abspielposition: senkrechte Linie, über einen Timer mit 60 Hz aus `positionTicks()`; die Ansicht folgt der Linie beim Systemwechsel.
- Ohne Riff: Text „Preset wählen und Neu erzeugen drücken.“ Bei `legacyRiff()`: Band mit dem Hinweis aus P7.2.
- Spielbarkeits-Warnungen (`ShiftsPerBar`) markieren den Takt im Kopf mit einem Zeichen und Tooltip.

- [ ] **Schritt 1: Tests schreiben** (Tag `[app][tabview]`): `selectEvent (3)` und Taste M kippen PalmMute an Ereignis 3 der Sitzung; Entf verringert die Ereigniszahl; Pfeil hoch erhöht `midi` des Ereignisses um 1; Klick auf den Kopfknopf von Takt 2 ändert nur Takt 2; bei Polymeter ist der Kopfknopf abgeschaltet; ohne Riff zeigt die Ansicht den Leertext (Bildvergleich: nicht einfarbig, keine Ausnahme); das Bildschirmfoto mit Thrash Seed 1 hat an der Stelle jeder Bundzahl dunkle und helle Pixel (Zahl sichtbar).
- [ ] **Schritt 2: Rot prüfen.** **Schritt 3: Implementieren.** **Schritt 4: Grün prüfen** mit `TEST-APP "[tabview],[screenshot]"`, Bildschirmfotos der drei Presets ansehen und mit den ASCII-Golden-Dateien vergleichen (gleiche Bünde, gleiche Reihenfolge).
- [ ] **Schritt 5: Commit.** `git commit -m "Add tablature view with selection, bar regeneration and playhead"`

---

### P7.8 [Sonnet]: Erklärung, Messwerte, Variation, Dateien, Export

**Files:** Create `app/src/ui/InfoPanel.h/.cpp`, `app/src/ui/BottomBar.h/.cpp`, `app/src/ui/Dialogs.h/.cpp`, `app/src/ui/MidiDragButton.h/.cpp`. Modify `app/src/ui/MainComponent.cpp`. Test `tests/app/InfoPanelTests.cpp`, `tests/app/FileActionsTests.cpp`.

**Interfaces:**
- Consumes: `explainText`, `riff::metricRows`, `Session`, `writeMidiFile`, `writeTempMidi`, `riff::toMusicXml`, `riff::toAsciiTab`, `AudioEngine::deviceManager`.
- Produces: `riffapp::InfoPanel (Session&)`, `riffapp::BottomBar (Session&)`, Funktionen `bool saveProjectTo (Session&, const juce::File&, juce::String& error)`, `bool openProjectFrom (Session&, const juce::File&, juce::String& error)`, `bool exportTo (Session&, ExportKind, const juce::File&, juce::String& error)` mit `enum class ExportKind { Midi, MusicXml, AsciiTab }`.

Vorgaben:
- **Erklärung:** Liste der Sätze aus `explainText` in Reihenfolge der Stufen, gruppiert nach Form, Rhythmus, Töne, Griffbrett, Technik, Drums. Ein Klick auf einen Eintrag mit Taktnummer scrollt die TAB-Ansicht dorthin. Quelle als Tooltip mit vollständiger Angabe.
- **Messwerte:** je Zeile aus `metricRows` der deutsche Name mit Ein-Satz-Erklärung als Tooltip, der Wert mit zwei Nachkommastellen, ein Balken mit markiertem Zielbereich und ein Wort: „im Zielbereich“, „darunter“, „darüber“, „kein Ziel“. Darunter die Spielbarkeit: höchster Bund, größte Spannweite, schnellste Anschlagsfolge, Lagenwechsel je Takt, Warnungen. Hinweis unter der Tabelle: „Zielbereiche stammen aus eigenen Referenz-Riffs (Praxis-Default).“ Namen: Synkopierung (LHL je Takt), Abstand zum Schlag (WNBD), Vielfalt der Notenabstände, Vielfalt der Tonklassen, Gleichmäßigkeit der Takte, Griffaufwand je Note.
- **Variation:** Auswahl des Operators (deutsche Namen: Drehen, Verschieben, Dehnen, Stauchen, Fragment, Synkope hinzufügen, Synkope entfernen, Sequenz, Umkehrung, Krebs, Töne dehnen, Tonfragment), Zahlenfeld für `a`, wo der Operator es nutzt, Auswahl Slot („ganzes Riff“ oder Slot-Beschriftung), „Anwenden“. Tonhöhen-Operatoren sind im Modus „nur Rhythmus“ abgeschaltet. Nicht anwendbar: Meldung in der Hinweiszeile. Daneben Rückgängig und Wiederholen.
- **Dateien:** Projekt speichern (`.riffforge`, JSON), Speichern unter, Öffnen. Bei ungespeicherten Änderungen fragt die App vor Öffnen, Presetwechsel und Beenden. Dateifehler erscheinen als Dialog mit dem Fehlertext; die Sitzung bleibt unverändert.
- **Export:** Menü mit „MIDI-Datei“, „MusicXML mit TAB“, „ASCII-TAB“, „ASCII-TAB in die Zwischenablage“. Vorgeschlagener Dateiname `<preset>-<seedRhythmus>-<seedTöne>`.
- **MIDI ziehen:** Ein Feld „MIDI ziehen“; beim Ziehen entsteht über `writeTempMidi` eine Datei und wird als Datei nach außen gezogen (Ziel: Cubase-Spur). Prüfschritt: in `build/_deps/juce-src/modules/juce_gui_basics/mouse` `DragAndDropContainer::performExternalDragDropOfFiles` nachlesen (Signatur, Aufruf aus `mouseDrag`).
- **Audio-Einstellungen:** Dialog mit der JUCE-Komponente zur Geräteauswahl (Prüfschritt aus P6.5), dazu Regler für Gitarre, Drums, Klick, Verzerrung und Klangfarbe. Werte landen in `AppSettings`.
- **Hinweiszeile:** zeigt `Session::notice()` und Gerätemeldungen.
- Prüfschritt für Dateidialoge: `juce::FileChooser` in JUCE 9 (asynchroner Aufruf) nachlesen.

- [ ] **Schritt 1: Tests schreiben.** Tag `[app][info]`: die Erklärungsliste hat so viele Zeilen wie `result().riff.explanation`; die Messwerttabelle hat 6 Zeilen; ein Wert im Zielbereich zeigt „im Zielbereich“; ohne Zielbereich „kein Ziel“; im Modus „nur Rhythmus“ sind die Tonhöhen-Operatoren abgeschaltet; „Anwenden“ mit Drehen 1 ändert das Riff, Rückgängig stellt es her. Tag `[app][files]`: `saveProjectTo` und `openProjectFrom` in einem Temp-Ordner ergeben denselben Zustand und `dirty()` falsch; `openProjectFrom` mit einer Textdatei voller Unsinn liefert `false` mit Fehlertext und lässt die Sitzung unverändert; `exportTo` je Art legt eine nicht leere Datei an, die MIDI-Datei lässt sich mit JUCE lesen und hat 3 Spuren, die MusicXML-Datei parst; `exportTo` in einen nicht vorhandenen Ordner liefert `false`; der Start des Ziehens legt die Temp-Datei an.
- [ ] **Schritt 2: Rot prüfen.** **Schritt 3: Implementieren.** **Schritt 4: Grün prüfen** mit `TEST-APP "[info],[files],[screenshot]"`; Bildschirmfotos der Reiter „Erklärung“ und „Messwerte“ ansehen.
- [ ] **Schritt 5: Commit.** `git commit -m "Add explanation, metrics, variation bar, project files, export and MIDI drag"`

---

### P7.9 [Opus]: Kritik und Politur mit Impeccable

**Files:** Modify Dateien in `app/src/ui/`. Bildschirmfotos nach `docs/ui/screenshots/`.

Vorgabe des Nutzers: Jede Oberfläche wird vor „fertig“ mit dem Skill `impeccable` kritisiert und poliert.

- [ ] **Schritt 1: Bildschirmfotos erzeugen.** `TEST-APP "[screenshot]"` um diese Zustände erweitern und ausführen: Start ohne Riff; Thrash gekoppelt; Slam Breakdown; Djent Polymeter 8 Takte; Modus „nur Rhythmus“; Reiter „Messwerte“; Parameterbereich mit geöffneter Gruppe „Tonhöhe“; kein Audiogerät; Datei von anderem Programmstand; jeweils 1280 x 800, zwei davon auch 1100 x 700 und 1920 x 1080.
- [ ] **Schritt 2: Skill laden.** `impeccable` über das Skill-Werkzeug laden und seine Kritik auf die Bildschirmfotos und die laufende App anwenden. Kontext für den Skill: native Windows-App mit JUCE, Zielnutzer ist Gitarrist mit wenig Software-Erfahrung, Hauptaufgabe ist Erzeugen, Anhören, Verändern, Exportieren.
- [ ] **Schritt 3: Befunde einordnen.** Jeder Befund kommt in eine von drei Listen: wird behoben; gilt für diese Plattform nicht (mit einem Satz Begründung, zum Beispiel CSS, Web-Breakpoints, Browser-Verhalten); offen für den Nutzer (Geschmacksfrage mit Empfehlung).
- [ ] **Schritt 4: Beheben.** Jede Änderung über `Look`-Konstanten oder die betroffene Komponente. Kein Verhalten ändern; ändert ein Befund Verhalten oder Umfang, geht er in die Liste „offen für den Nutzer“. Nach den Änderungen `TEST-APP` vollständig grün.
- [ ] **Schritt 5: Zweiter Durchgang.** Bildschirmfotos neu erzeugen, Kritik wiederholen. Ende, wenn kein Befund der Liste „wird behoben“ übrig ist.
- [ ] **Schritt 6: Tastatur und Lesbarkeit prüfen.** Jede Funktion der Kopf- und Fußleiste ist mit Tab und Enter erreichbar; der Fokus ist sichtbar; Text auf Hintergrund hat ein Kontrastverhältnis von mindestens 4,5 zu 1 (aus den `Look`-Farben gerechnet, als Test Tag `[app][look]`); bei 1100 x 700 ist kein Text abgeschnitten.
- [ ] **Schritt 7: Commit.** Endgültige Bildschirmfotos nach `docs/ui/screenshots/`. `git commit -m "Polish UI after Impeccable critique"`. Die drei Listen aus Schritt 3 stehen im Phasenbericht.

---

### P7.10 [Sonnet]: Gesamtprüfung, Hörbeispiele, README, Abnahme

**Files:** Modify `README.md`, `tests/app/ExportSamplesTests.cpp`. Create `docs/abnahme-v1.md`.

- [ ] **Schritt 1: Hörbeispiele erzeugen.** Prüfschritt: in `build/_deps/juce-src/modules/juce_audio_formats` nachlesen, wie eine WAV-Datei geschrieben wird. Den Test `[samples]` erweitern: Für jedes der 18 Referenz-Riffs und für die 9 Golden-Riffs im Modus gekoppelt rendert er über `Sequencer` zwei Durchläufe mit Drum-Guide nach `build/samples/audio/<name>.wav` (48 kHz, 16 Bit, Stereo). Test: Dateien existieren, Länge passt zu Tempo und Taktzahl auf 10 ms genau, kein Sample ist Nicht-Zahl.
- [ ] **Schritt 2: Release bauen.** `cmake --build --preset release`, `ctest --preset release`. Alle Tests grün. Die EXE aus dem Release-Ordner starten; der Ordner `presets` liegt daneben.
- [ ] **Schritt 3: Durchlauf in der App** (vom Ausführenden, soweit er die App bedienen kann; sonst als offen melden). Für jedes der drei Presets: erzeugen; abspielen mit Loop und Metronom; Tempo ändern; Rhythmus sperren und Töne neu; Töne sperren und Rhythmus neu; einen Takt neu; eine Variation anwenden und rückgängig machen; einen Ton von Hand ändern; Projekt speichern, App neu starten, Projekt öffnen und dasselbe Riff sehen; alle vier Exporte; Stimmung auf 8 Saiten stellen und erzeugen. Erwartet: keine Fehlermeldung, kein Absturz, gleiche Seeds ergeben nach Neustart dasselbe Riff.
- [ ] **Schritt 4: README aktualisieren.** Status, was die App kann (fünf Sätze), Bauen und Starten, Bedienung in Kurzform, Exporte, Preset-Dateien (Verweis auf `presets/README.md`), Quellenlage (Verweis auf die Research und die Kennzeichen), Lizenzhinweis aus P0.2. Keine persönlichen Angaben.
- [ ] **Schritt 5: Abnahmeliste schreiben.** `docs/abnahme-v1.md` für den Nutzer, als Ankreuzliste:
  1. Die 18 Referenz-Riffs anhören (`build/samples/audio/ref-*.wav`): Klingt jedes nach seinem Genre? Würde man es spielen? Riffs, die durchfallen, mit Nummer notieren.
  2. Je Preset zehnmal „Neu erzeugen“: Genre erkennbar? Spielbar auf der eigenen Gitarre? Mindestens eines dabei, das man spielen würde?
  3. Djent: Ist das 4/4 der Drums gegen den Gitarrenzyklus hörbar?
  4. Slam: Hört man das Half-Feel? Thrash: Stimmen Gallops und Anschlagsrichtung?
  5. MIDI per Ziehen in Cubase: zwei Spuren, richtige Länge, richtiges Tempo.
  6. MusicXML in MuseScore (falls installiert): TAB stimmt mit der App überein.
  7. Erklärung und Messwerte: verständlich?
  Dazu der Hinweis: Fällt in Punkt 1 ein Referenz-Riff durch, werden Riff und Zielbereiche neu erstellt (P4.8), bevor Version 1 als abgenommen gilt.
- [ ] **Schritt 6: Commit und Push.** `git commit -m "Add audio samples, release checks, README and acceptance checklist"`, danach Git-Ablauf Schritt 3. Phasenbericht mit: was geprüft wurde und wie, was nur der Nutzer prüfen kann (Hören, Cubase, eigenes Spielgefühl), offene Punkte aus P7.9.
