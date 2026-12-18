# riff-forge

Lokale Windows-App, die Gitarrenriffs (6–8 Saiten) mit regelbasierter Riffing-Logik erzeugt:
Rhythmus, Tonhöhen und die Kopplung beider in beide Richtungen. Reproduzierbar per Seed,
jede Entscheidung erklärbar. Native C++20-App auf JUCE 9.

Status: Version 1 gebaut (Phasen 0 bis 7), wartet auf die Abnahme durch Anhören: [docs/abnahme-v1.md](docs/abnahme-v1.md).

## Was die App kann

Sie erzeugt Riffs für drei Genres: Thrash Metal, Brutal Death/Slam und Djent/Progressive Metal. Dabei setzt sie
Rhythmus, Töne und Griffbrett nach Regeln aus der Research zusammen. Es gibt drei Modi: nur Rhythmus, nur Töne oder beides
gekoppelt. Rhythmus oder Töne lassen sich sperren, während der andere Teil neu entsteht. Jede Entscheidung steht mit Quelle
in der Erklärung, und sechs Messwerte zeigen, ob das Riff im Zielbereich des Genres liegt. Die App spielt das Riff mit
gezupfter, verzerrter Synth-Saite und einer einfachen Drum-Spur ab und exportiert es als TAB, MusicXML oder MIDI.
Gleiche Seeds und Einstellungen ergeben immer dasselbe Riff.

- Design: [docs/superpowers/specs/2026-12-18-riff-forge-design.md](docs/superpowers/specs/2026-12-18-riff-forge-design.md)
- Research mit Quellen: [docs/research/2026-12-18-riff-generator-research.md](docs/research/2026-12-18-riff-generator-research.md)

## Bauen

Voraussetzungen: Windows 11, Visual Studio 2022 mit C++-Desktopentwicklung, CMake 4.2 oder neuer.
Beim ersten Konfigurieren lädt CMake JUCE, Catch2 und nlohmann/json (feste Versionen) per FetchContent;
danach läuft alles offline. Befehle aus dem Repo-Stamm, PowerShell:

```powershell
cmake --preset default
cmake --build --preset debug
ctest --preset debug
```

Die App liegt danach unter `build\RiffForge_artefacts\Debug\Riff Forge.exe`, das Konsolenprogramm unter
`build\Debug\riffcli.exe`, die Tests unter `build\Debug\RiffCoreTests.exe` und `build\Debug\RiffAppTests.exe`.

Für eine Version zum Weitergeben oder Benutzen: `cmake --build --preset release`. Die EXE liegt dann unter
`build\RiffForge_artefacts\Release\Riff Forge.exe`, der Ordner `presets` daneben. Ohne eigenen Build: Jeder Push baut in
GitHub Actions (Workflow „Build and test“). Das Artefakt `riff-forge-windows` enthält die EXE, die Presets und die Bildschirmfotos.

## Bedienung in Kurzform

1. Oben links ein Preset wählen, „Neu erzeugen“ drücken (Strg+G).
2. Leertaste spielt ab oder stoppt. Loop, Metronom und Tempo stehen rechts oben, die Lautstärken unter „Audio“.
3. „Rhythmus sperren“ oder „Töne sperren“ hält einen Teil fest; „neu“ über einem Takt erzeugt nur diesen Takt neu.
4. Links stehen alle Parameter mit ihrer Quelle. Unten wendet „Variation“ einen benannten Schritt auf das Riff an.
5. In der TAB eine Note anklicken: M schaltet Palm-Mute, A den Akzent, Entf macht eine Pause, Pfeil hoch/runter verschiebt
   um einen Halbton, Pfeil links/rechts wählt die Nachbarnote, Esc hebt die Auswahl auf.
6. Strg+Z und Strg+Y für Rückgängig und Wiederholen, Strg+S speichert (Strg+Umschalt+S unter neuem Namen),
   Strg+O öffnet, Strg+E öffnet das Exportmenü. „MIDI ziehen“ zieht die MIDI-Datei direkt in eine DAW.

Presets sind JSON-Dateien im Ordner `presets`; Aufbau und Pflicht-Quellen: [presets/README.md](presets/README.md).
Jeder Wert trägt ein Quellenkennzeichen. Werte ohne Beleg aus der Research heißen „Praxis-Default“ und sind Annahmen,
siehe Abschnitt „Annahmen und unsichere Fakten“ im [Plan](docs/superpowers/plans/2026-12-18-riff-forge-v1.md).

## Hörbeispiele

`RiffAppTests "[.samples]"` rendert WAV-Dateien nach `build\samples\audio` (oder in den Ordner aus `RIFF_SAMPLES_DIR`):
die 18 Referenz-Riffs (`ref-<genre>-<n>.wav`) und je drei erzeugte Riffs pro Genre, mit und ohne Drums.

## Exporte

Ein Riff lässt sich als ASCII-TAB (`.txt`), als MusicXML mit TAB-Notation und als MIDI-Datei (Format 1) exportieren; `riffcli gen` schreibt die Textformate mit `--out-ascii`, `--out-xml` und `--out-rifftext`. Die MIDI-Datei hat drei Spuren: Tempo und Taktarten, Gitarre (Kanal 1, GM 31) und Drum-Guide (Kanal 10). Palm-Mute und Akzent erscheinen in MIDI nur als Anschlagstärke (84 und 118 gegenüber 100).

## Lizenzhinweis zu Abhängigkeiten

Der riff-forge-Quelltext steht unter MIT. JUCE 9 ist doppelt lizenziert (AGPLv3 oder kommerzielle JUCE-Lizenz mit EULA);
eine weitergegebene EXE enthält JUCE-Code und muss daher entweder unter den Bedingungen der AGPLv3 (Quelltext der gesamten EXE
bereitstellen) oder unter einer gekauften JUCE-Lizenz stehen. `JUCE_ASIO=1` baut ohne zusätzliches SDK, weil JUCE die
ASIO-Header (SDK 2.3) mitliefert; diese stehen laut JUCE-Stückliste wahlweise unter der Steinberg-ASIO-Lizenz oder GPL-3.0.
Die Steinberg-Lizenz verlangt vor einer Veröffentlichung unter ihr eine von Steinberg unterzeichnete Vereinbarung; unter GPL-3.0
gilt dieselbe Weitergabe-Pflicht wie bei der AGPL. Für rein private Nutzung der selbst gebauten EXE entsteht keine Weitergabe.
## Lizenz

MIT, siehe [LICENSE](LICENSE).
