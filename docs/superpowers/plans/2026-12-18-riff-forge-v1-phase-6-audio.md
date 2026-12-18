# Phase 6: Audio

Teil von `2026-12-18-riff-forge-v1.md`. Dort stehen Global Constraints, Quellen, Kurzbefehle und Git-Ablauf.

**Branch:** `phase-6-audio`
**Ergebnis:** Die App spielt eine Zeitliste sample-genau ab: Gitarre als physikalisch modellierte gezupfte Saite mit Palm-Mute und Verzerrung, Drum-Guide und Metronom synthetisiert, Loop und Tempo. Keine Samples.

Gemeinsame Festlegungen:
- Klassen liegen in `app/src/audio/`, Namespace `riffapp`. `StringVoice`, `DrumSynth` und `Scheduler` kommen ohne JUCE aus und werden direkt getestet.
- Die Saite gehört zur Karplus-Strong-Familie (Karplus & Strong 1983; Erweiterungen nach Jaffe & Smith 1983; beide nicht in der Research, vom Ausführenden nachzuschlagen). Alle Klangparameter dieser Phase sind `PRAXIS`. Ziel ist ein klar erkennbarer, taktgenauer Kontrollklang, kein realistischer Gitarrenton (Nicht-Ziel im Design).
- Im Audio-Thread: keine Speicheranforderung, keine Sperre, die blockieren kann, keine Dateizugriffe.
- Rauschen kommt aus `riff::Rng`, damit gleiche Eingaben gleiche Samples ergeben.
- Hilfen für Tests in `tests/support/AudioTestUtils.h`: `double estimateFrequency (std::span<const float>, double sampleRate, double expectedHz)` (Autokorrelation im Bereich ±6 % um den Erwartungswert, parabolische Verfeinerung), `double rms (std::span<const float>)`, `bool allFinite (std::span<const float>)`.

---

### P6.1 [Opus]: Saitenmodell `StringVoice`

**Files:** Create `app/src/audio/StringVoice.h`, `app/src/audio/StringVoice.cpp`, `tests/support/AudioTestUtils.h`. Test `tests/app/StringVoiceTests.cpp`.

**Interfaces (Produces):**

```cpp
class StringVoice {
public:
    void prepare (double sampleRate, double lowestHz);     // allocates the delay line once
    void noteOn (double hz, float velocity01, bool palmMute, bool dead, std::uint64_t noiseSeed);
    void noteOff();
    float tick();
    bool active() const;
};
```

Aufbau:
- Schleife aus Verzögerungsleitung, Dämpfungsfilter und Verlustfaktor. Schleifenlänge in Samples `sr / hz`. Ganzzahliger Teil als Verzögerung, Bruchteil über ein Allpass erster Ordnung (Stimmkorrektur nach Jaffe & Smith). Die Verzögerung des Dämpfungsfilters wird abgezogen.
- Dämpfungsfilter: `y = (1 - S) * x[n] + S * x[n-1]` mit Helligkeit S. Verlustfaktor je Durchlauf aus der Abklingzeit: `rho = 10^(-3 / (hz * T60))`.
- Zustände: offen `T60 = 4,0 s`, `S = 0,3`; Palm-Mute `T60 = 0,18 s`, `S = 0,5`; Dead `T60 = 0,04 s`, `S = 0,5`; nach `noteOff` `T60 = 0,05 s`.
- Anregung bei `noteOn`: Die Verzögerungsleitung wird mit Rauschen aus `riff::Rng (noiseSeed, std::uint64_t (riff::Stage::Synth))` im Bereich -1..1 gefüllt, mit einem einpoligen Tiefpass geglättet (Koeffizient `0,2 + 0,7 * velocity01`), dann Anschlagposition als Kamm `x[n] - x[n - round (0,13 * Länge)]`, skaliert mit `velocity01`. Bei Palm-Mute zusätzlich ein zweiter Tiefpassdurchgang.
- Gleichanteilsfilter am Ausgang. `active()` wird falsch, wenn der Betrag 4096 Samples lang unter 1e-5 liegt.
- `noteOn` auf einer klingenden Stimme ersetzt den Ton (eine Saite, ein Ton).

- [ ] **Schritt 1: Tests schreiben** (Tag `[app][string]`): Für `midi` 30, 40, 52, 64, 76 bei 44100 und 48000 Hz weicht die geschätzte Frequenz (Fenster 0,1 s bis 1,1 s) höchstens 5 Cent von `440 * 2^((midi - 69) / 12)` ab; RMS im Fenster 300–400 ms ist bei Palm-Mute kleiner als 10 % des offenen Tons; der offene Ton hat im Fenster 1,0–1,1 s mehr als 5 % des RMS der ersten 100 ms; 200 ms nach `noteOff` liegt der RMS unter 1 % des Werts davor; Dead klingt nach 150 ms unter 1 % des Anfangs; gleicher `noiseSeed` ergibt bitgleiche Samples, ein anderer nicht; alle Samples endlich und im Betrag höchstens 2,0 über 5 s; spätestens 1 s nach `noteOff` ist `active()` falsch und `tick()` liefert genau 0; `noteOn` während eines Tons ergibt keine Nicht-Zahl.
- [ ] **Schritt 2: Rot prüfen.** **Schritt 3: Implementieren.** **Schritt 4: Grün prüfen** mit `TEST-APP "[string]"`.
- [ ] **Schritt 5: Commit.** `git commit -m "Add plucked string voice with palm mute"`

---

### P6.2 [Sonnet]: Gitarre aus Saitenstimmen und Verzerrung

**Files:** Create `app/src/audio/GuitarSynth.h`, `app/src/audio/GuitarSynth.cpp`. Test `tests/app/GuitarSynthTests.cpp`.

**Interfaces:**
- Consumes: `StringVoice`.
- Produces:

```cpp
struct GuitarSound { float drive = 0.6f; float tone = 0.5f; float level = 0.8f; };   // each 0..1
class GuitarSynth {
public:
    void prepare (double sampleRate, int strings);          // 6..8 voices, one per string
    void setSound (const GuitarSound&);
    void resetNoise();                                       // restarts the per-note noise counter
    void noteOn (int string, int midi, int velocity, bool palmMute, bool dead);
    void noteOff (int string);
    void allOff();
    void render (float* mono, int numSamples);               // overwrites
};
```

Aufbau: Summe der Stimmen -> Hochpass 90 Hz -> Verstärkung `1 + drive * 60` -> `tanh` -> Tiefpass zweiter Ordnung bei `2500 + tone * 4500` Hz -> `level` -> weiche Begrenzung auf ±1. Der `noiseSeed` jeder Note ist ein Zähler ab 1, der bei `resetNoise` neu beginnt.

- [ ] **Schritt 1: Prüfschritt.** In `build/_deps/juce-src/modules/juce_dsp` nachsehen, ob und wie `juce::dsp::Oversampling` und die IIR-Filter für einzelne Mono-Blöcke genutzt werden. Ist vierfaches Oversampling mit wenigen Zeilen möglich, wird es um die `tanh`-Stufe gelegt; sonst entfällt es und die Filter werden als einfache Biquads selbst geschrieben. Die Entscheidung steht in der Commit-Nachricht.
- [ ] **Schritt 2: Tests schreiben** (Tag `[app][guitar]`): ohne Note ist die Ausgabe genau 0; ein Ton auf Saite 0 ergibt nach 50 ms RMS > 0,01; 8 Saiten gleichzeitig mit Stärke 127: kein Sample über 1,0 im Betrag, alle endlich; `drive = 0` und `drive = 1` ergeben unterschiedliche Ausgaben; nach `allOff` fällt der RMS binnen 300 ms unter 0,001; zwei Läufe mit `resetNoise` vorab sind bitgleich; `noteOn` auf Saite 7 bei 6 Saiten wird ignoriert; Blockgrößen 1, 64 und 480 ergeben dieselbe Ausgabe mit Abweichung höchstens 1e-5.
- [ ] **Schritt 3: Rot prüfen.** **Schritt 4: Implementieren.** **Schritt 5: Grün prüfen** mit `TEST-APP "[guitar]"`.
- [ ] **Schritt 6: Commit.** `git commit -m "Add guitar synth with one voice per string and distortion"`

---

### P6.3 [Sonnet]: Drum-Guide-Klang und Metronom

**Files:** Create `app/src/audio/DrumSynth.h`, `app/src/audio/DrumSynth.cpp`. Test `tests/app/DrumSynthTests.cpp`.

**Interfaces (Produces):**

```cpp
class DrumSynth {
public:
    void prepare (double sampleRate);
    void trigger (riff::DrumVoice, int velocity);
    void triggerClick (bool accent);
    void renderDrums (float* mono, int numSamples);     // overwrites
    void renderClick (float* mono, int numSamples);     // overwrites
};
```

Klänge: Kick: Sinus mit Tonhöhenfall von 120 auf 45 Hz in 60 ms, Abklingzeit 180 ms, dazu 2 ms Rauschklick. Snare: Rauschen durch Bandpass um 1800 Hz, Abklingzeit 140 ms, plus Sinus 190 Hz mit 80 ms. Hi-Hat: Rauschen über Hochpass 7 kHz, 40 ms. Crash: Rauschen über Hochpass 4 kHz, 900 ms. Klick: Sinus 1000 Hz, mit Betonung 1500 Hz, 20 ms. Rauschen aus `riff::Rng (1, Stage::Synth)`, bei `prepare` zurückgesetzt. Jede Stimme einfach vorhanden; ein neuer Schlag startet sie neu.

- [ ] **Schritt 1: Tests schreiben** (Tag `[app][drums]`): ohne Schlag ist die Ausgabe 0; je Stimme ist das erste Sample ungleich 0 das am Blockanfang ausgelöste und der RMS fällt nach der dreifachen Abklingzeit unter 1 % des Anfangs; Kick: geschätzte Frequenz im Fenster 80–180 ms liegt zwischen 40 und 60 Hz; Klick mit Betonung hat mehr Nulldurchgänge in 20 ms als ohne; Stärke 127 ist lauter als 60; alle Samples endlich und im Betrag höchstens 1,0; zwei Läufe nach `prepare` sind bitgleich.
- [ ] **Schritt 2: Rot prüfen.** **Schritt 3: Implementieren.** **Schritt 4: Grün prüfen** mit `TEST-APP "[drums]"`.
- [ ] **Schritt 5: Commit.** `git commit -m "Add synthesised drum guide voices and metronome click"`

---

### P6.4 [Opus]: Sample-genauer Ablauf

**Files:** Create `app/src/audio/Scheduler.h`, `app/src/audio/Scheduler.cpp`, `app/src/audio/Sequencer.h`, `app/src/audio/Sequencer.cpp`. Test `tests/app/SchedulerTests.cpp`, `tests/app/SequencerTests.cpp`.

**Interfaces:**
- Consumes: `riff::Performance`, `GuitarSynth`, `DrumSynth`.
- Produces:

```cpp
struct ScheduledEvent { enum class Kind { NoteOff, NoteOn, Drum, Click };
                        Kind kind = Kind::NoteOn; int sampleOffset = 0; int string = 0; int midi = 0; int velocity = 0;
                        std::uint16_t artic = 0; riff::DrumVoice voice = riff::DrumVoice::Kick; bool accent = false; };
class Scheduler {                                            // timing only, no audio
public:
    void setPerformance (const riff::Performance*);          // may be nullptr; keeps the tick position modulo the new length
    void setTiming (double bpm, double sampleRate);          // re-anchors at the current position
    void setLoop (bool);
    void rewind();
    void advance (int numSamples, std::vector<ScheduledEvent>& out);   // appends; out keeps its capacity
    double positionTicks() const;
    bool finished() const;                                   // only when loop is off
};

class Sequencer {
public:
    void prepare (double sampleRate, int maxBlock);
    void setPerformance (std::shared_ptr<const riff::Performance>);    // message thread
    void collectGarbage();                                             // message thread, releases retired performances
    void setTempo (double bpm); void setLoop (bool); void setMetronome (bool);
    void setLevels (float guitar, float drums, float click, float master);
    void setGuitarSound (const GuitarSound&);
    void play(); void stop();                                          // stop rewinds
    bool isPlaying() const; double positionTicks() const;              // atomics
    void process (float* left, float* right, int numSamples);          // audio thread
};
```

Regeln `Scheduler`:
- `samplesPerTick = sampleRate * 60 / (bpm * 960)`. Ein Ereignis am absoluten Tick T (Schleifendurchlauf mal `totalLength()` plus Position) liegt auf Sample `anchorSample + llround ((T - anchorTick) * samplesPerTick)`. `anchorSample` und `anchorTick` werden bei `rewind`, `setTiming` und `setPerformance` auf den aktuellen Stand gesetzt. Dadurch gibt es keine aufsummierte Abweichung über Schleifen.
- Ereignisse desselben Samples in der Reihenfolge NoteOff, NoteOn, Drum, Click.
- Klicks auf jedem Schlag jedes Takts aus `Performance::bars`, betont am Taktanfang.
- Am Schleifenende erhalten alle noch klingenden Saiten ein NoteOff. Ohne Schleife endet der Ablauf bei `totalLength()`; `finished()` wird wahr.
- Ohne Zeitliste oder bei Länge 0 entstehen keine Ereignisse.

Regeln `Sequencer`:
- Übergabe der Zeitliste: Der Nachrichten-Thread legt den `shared_ptr` unter einem `juce::SpinLock` in `pending_`. Der Audio-Thread versucht am Blockanfang, die Sperre ohne Warten zu bekommen; gelingt es und liegt etwas vor, tauscht er `current_` und `pending_` (nur Zeigertausch). Die alte Zeitliste liegt danach in `pending_` und wird im Nachrichten-Thread durch das nächste `setPerformance` oder `collectGarbage` freigegeben. Im Audio-Thread wird nie freigegeben.
- `process` teilt den Block an den Ereignisgrenzen und rendert dazwischen Gitarre, Drums und Klick; Summe mit den Pegeln auf beide Kanäle. Bei `stop`: alle Töne aus, Position 0, `GuitarSynth::resetNoise`.
- Tempo, Schleife, Metronom und Pegel sind atomare Werte.
- Wechselt die Zeitliste während der Wiedergabe, gilt sie ab dem nächsten Block; alle Saiten erhalten NoteOff.

- [ ] **Schritt 1: Prüfschritt.** `juce::SpinLock` und seinen nicht blockierenden Sperrversuch in `build/_deps/juce-src/modules/juce_core/threads` nachlesen.
- [ ] **Schritt 2: Tests `Scheduler` schreiben** (Tag `[app][scheduler]`), Zeitliste aus vier Vierteln in einem Takt 4/4: bei 120 BPM und 48000 Hz liegen die NoteOn auf den Samples 0, 24000, 48000, 72000 und der zweite Durchlauf beginnt bei 96000; bei 137 BPM und 44100 Hz weicht über 100 Durchläufe kein NoteOn mehr als 0,5 Sample von `T * samplesPerTick` ab; die Folge der absoluten Samplepositionen ist für Blockgrößen 1, 64, 441 und 4096 gleich; NoteOff steht bei gleichem Sample vor NoteOn; mit Metronom 4 Klicks je Takt, der erste betont; 7/8 ergibt 7 Klicks; ohne Schleife ist `finished()` nach `totalLength()` wahr und es kommen keine Ereignisse mehr; Tempowechsel mitten im Takt: `positionTicks()` springt nicht und das nächste Ereignis liegt am neuen Raster; Wechsel der Abtastrate über `setTiming` mitten im Takt: Position bleibt (Review Focus 5); `setPerformance (nullptr)`: keine Ereignisse, kein Absturz; Wechsel auf eine kürzere Zeitliste: Position liegt danach innerhalb der neuen Länge.
- [ ] **Schritt 3: Tests `Sequencer` schreiben** (Tag `[app][sequencer]`): ohne `play` ist die Ausgabe 0; nach `play` mit einer Zeitliste ist der RMS der ersten Sekunde > 0,001; links und rechts sind gleich; `stop` setzt `positionTicks()` auf 0 und die Ausgabe klingt binnen 300 ms aus; zwei Läufe ab `stop`/`play` ergeben dieselben Samples; `setPerformance` während `process` in einem zweiten Thread (1000 Wechsel, 2 s Audio) ergibt keine Nicht-Zahl und keinen Absturz; `process` mit 0 Samples ist erlaubt; Master-Pegel 0 ergibt Stille.
- [ ] **Schritt 4: Rot prüfen.** **Schritt 5: Implementieren.** **Schritt 6: Grün prüfen** mit `TEST-APP "[scheduler],[sequencer]"`.
- [ ] **Schritt 7: Commit.** `git commit -m "Add sample-accurate scheduler and sequencer with lock-free hand-over"`

---

### P6.5 [Sonnet]: Audiogerät

**Files:** Create `app/src/audio/AudioEngine.h`, `app/src/audio/AudioEngine.cpp`. Modify `app/src/MainWindow.cpp` (vorläufiger Wiedergabeknopf). Test `tests/app/AudioEngineTests.cpp`.

**Interfaces:**
- Consumes: `Sequencer`.
- Produces:

```cpp
class AudioEngine : public juce::AudioIODeviceCallback {
public:
    juce::String initialise (const juce::String& savedStateXml);   // empty = ok, otherwise a message for the user
    void shutdown();
    bool hasDevice() const;
    juce::String stateXml() const;
    juce::AudioDeviceManager& deviceManager();
    Sequencer& sequencer();
    void prepareBlock (double sampleRate, int maxBlock);            // called from the device callback and from tests
    void renderBlock (float* const* outputs, int numChannels, int numSamples);
};
```

- [ ] **Schritt 1: Prüfschritt.** In `build/_deps/juce-src/modules/juce_audio_devices` nachlesen: die rein virtuellen Methoden von `juce::AudioIODeviceCallback` in JUCE 9, `AudioDeviceManager::initialise` (Parameter, Rückgabe), Speichern und Laden des Gerätezustands als XML, und in `juce_audio_utils` die Komponente für die Geräteauswahl (`AudioDeviceSelectorComponent`, wird in P7.8 gebraucht). Die Signaturen aus den Headern verwenden.
- [ ] **Schritt 2: Tests schreiben** (Tag `[app][engine]`), ohne echtes Gerät über `prepareBlock`/`renderBlock`: nach `sequencer().play()` mit Zeitliste liefert `renderBlock` mit 2 Kanälen Ton auf beiden; mit 1 Kanal Ton; mit 0 Kanälen kein Absturz; mit 4 Kanälen sind die Kanäle 3 und 4 still; erneutes `prepareBlock` mit 44100 statt 48000 während der Wiedergabe: kein Absturz, `positionTicks()` läuft weiter, Ausgabe endlich (Review Focus 5); Blockgröße über `maxBlock` wird in Teilen verarbeitet; `initialise` mit unbrauchbarem XML-Text liefert keinen Absturz.
- [ ] **Schritt 3: Rot prüfen.** **Schritt 4: Implementieren.** `initialise` öffnet 0 Eingänge und 2 Ausgänge mit dem gespeicherten Zustand, sonst das Standardgerät. Scheitert das, bleibt die App benutzbar; `hasDevice()` ist falsch und die Meldung lautet „Kein Audiogerät gefunden. Wiedergabe ist aus, Erzeugen und Export funktionieren.“ Im Fenster entsteht ein vorläufiger Knopf „Test abspielen“, der das Golden-Riff `thrash-coupled-seed1` in Schleife spielt (wird in P7 ersetzt).
- [ ] **Schritt 5: Grün prüfen** mit `TEST-APP "[engine]"`, danach `TEST-ALL`.
- [ ] **Schritt 6: Hörprobe durch den Ausführenden, soweit möglich.** App starten, „Test abspielen“: Es gibt Ton, kein Knacken im Dauerbetrieb über 60 s, Stop beendet den Ton. Kann der Ausführende nichts hören, steht im Phasenbericht „Wiedergabe nur über Tests geprüft, Hörprobe durch den Nutzer offen“.
- [ ] **Schritt 7: Commit und Push.** `git commit -m "Add audio device engine with graceful fallback"`, danach Git-Ablauf Schritt 3.
