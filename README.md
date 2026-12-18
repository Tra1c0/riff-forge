# riff-forge

Lokale Windows-App, die Gitarrenriffs (6–8 Saiten) mit regelbasierter Riffing-Logik erzeugt:
Rhythmus, Tonhöhen und die Kopplung beider in beide Richtungen. Reproduzierbar per Seed,
jede Entscheidung erklärbar. Native C++20-App auf JUCE 9.

Status: Phase 0 (Gerüst).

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
