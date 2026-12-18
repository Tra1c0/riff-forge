# Phase 0: Gerüst

Teil von `2026-12-18-riff-forge-v1.md`. Dort stehen Global Constraints, Quellen, Kurzbefehle und Git-Ablauf.

**Branch:** `phase-0-scaffold`
**Ergebnis:** Das Projekt baut. Es gibt die Bibliothek `riffcore`, das Konsolenprogramm `riffcli`, die App `RiffForge` mit leerem Fenster und zwei Testprogramme, die über `ctest` laufen.

Vorbild für Aufbau und Stil, nur lesen: `C:\STRATA\CMakeLists.txt`, `C:\STRATA\CMakePresets.json`, `C:\STRATA\cmake\Dependencies.cmake`. Nichts daraus kopieren; Struktur nachbauen.

---

### P0.1 [Sonnet]: Build-Gerüst mit `riffcore`, `riffcli` und Kern-Tests

**Files:**
- Create: `CMakeLists.txt`, `CMakePresets.json`, `cmake/Dependencies.cmake`
- Create: `core/include/riffcore/Version.h`, `core/src/Version.cpp`
- Create: `tools/riffcli/Main.cpp`
- Test: `tests/core/SmokeTests.cpp`

**Interfaces:**
- Produces: `inline constexpr int riff::kEngineVersion = 1;` und `std::string riff::versionString();` (liefert `"riff-forge 0.1.0 (engine 1)"`). CMake-Ziele `riffcore` (STATIC), `riffcli`, `RiffCoreTests`. Compile-Definitionen für Tests: `RIFF_PRESETS_DIR`, `RIFF_TESTS_DIR` (absolute Pfade zu `presets/` und `tests/`).

- [ ] **Schritt 1: Test schreiben**

```cpp
#include "riffcore/Version.h"
#include <catch2/catch_test_macros.hpp>

TEST_CASE ("engine version is exposed", "[smoke]")
{
    REQUIRE (riff::kEngineVersion == 1);
    REQUIRE (riff::versionString() == "riff-forge 0.1.0 (engine 1)");
}
```

- [ ] **Schritt 2: CMake anlegen**

  - `cmake_minimum_required(VERSION 4.2)`, `project(RiffForge VERSION 0.1.0 LANGUAGES C CXX)`, C++20 ohne Erweiterungen, `CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>"`.
  - `cmake/Dependencies.cmake`: FetchContent für JUCE `9.0.7` (`https://github.com/juce-framework/JUCE.git`), Catch2 `v3.16.1` (`https://github.com/catchorg/Catch2.git`), nlohmann/json `v3.12.0` (`https://github.com/nlohmann/json/releases/download/v3.12.0/json.tar.xz`), `GIT_SHALLOW TRUE`.
  - `riffcore`: `target_include_directories(riffcore PUBLIC core/include)`, `target_link_libraries(riffcore PUBLIC nlohmann_json::nlohmann_json)`, MSVC-Optionen `/W4 /permissive- /utf-8`.
  - `riffcli`: `add_executable`, linkt nur `riffcore`. `Main.cpp` gibt bei `--version` `riff::versionString()` aus und endet mit 0, sonst Hilfetext und 2.
  - `RiffCoreTests`: linkt `riffcore` und `Catch2::Catch2WithMain`; `include(${catch2_SOURCE_DIR}/extras/Catch.cmake)`, `catch_discover_tests(RiffCoreTests DISCOVERY_MODE PRE_TEST)`, `enable_testing()`.
  - `CMakePresets.json` Version 6: Configure-Preset `default` (`binaryDir` `${sourceDir}/build`), Build-Presets `debug` und `release`, Test-Presets `debug` und `release` mit `outputOnFailure`.

- [ ] **Schritt 3: Rot prüfen.** `CONFIGURE`, dann `BUILD-CORE`. Erwartet: Fehler, weil `Version.h` fehlt.
- [ ] **Schritt 4: `Version.h`/`Version.cpp` schreiben.**
- [ ] **Schritt 5: Grün prüfen.** `BUILD-CORE; TEST-CORE "[smoke]"` meldet `All tests passed`. `cmake --build --preset debug --target riffcli; build\Debug\riffcli.exe --version` gibt den Versionsstring aus.
- [ ] **Schritt 6: Commit.** `git add -A; git commit -m "Add build skeleton with riffcore, riffcli and core tests"`

---

### P0.2 [Sonnet]: App-Gerüst, App-Tests und Lizenzprüfung

**Files:**
- Modify: `CMakeLists.txt`, `README.md`
- Create: `app/src/Main.cpp`, `app/src/MainWindow.h`, `app/src/MainWindow.cpp`
- Test: `tests/app/AppSmokeTests.cpp`

**Interfaces:**
- Produces: CMake-Ziele `riffapp` (INTERFACE-Bibliothek mit allen App-Quellen außer `Main.cpp`, linkt `riffcore`, `juce::juce_audio_utils`, `juce::juce_dsp`, empfohlene Config- und Warning-Flags), `RiffForge` (GUI-App, Produktname „Riff Forge“, Firmenname „riff-forge“) und `RiffAppTests`. Klasse `riffapp::MainWindow : juce::DocumentWindow` mit Konstruktor `MainWindow (juce::String name)`.
- Compile-Definitionen an `riffapp`: `JUCE_WEB_BROWSER=0`, `JUCE_USE_CURL=0`, `JUCE_DISPLAY_SPLASH_SCREEN=0`, `JUCE_ASIO=1`.

- [ ] **Schritt 1: Prüfschritt JUCE-CMake.** In `build/_deps/juce-src/docs/CMake API.md` die Signatur von `juce_add_gui_app` und die Pflichtargumente nachlesen. In `build/_deps/juce-src/modules/juce_gui_basics` nachsehen, wie ein Test ohne laufende App die GUI initialisiert (`juce::ScopedJuceInitialiser_GUI`). Muster dafür, nur lesen: `C:\STRATA\tests\EditorTests.cpp`.
- [ ] **Schritt 2: Prüfschritt Lizenz.** `build/_deps/juce-src/LICENSE.md` lesen. Prüfen, ob `JUCE_ASIO=1` ohne eigenes ASIO-SDK baut und unter welcher Lizenz das SDK in JUCE liegt. Ergebnis in zwei bis vier Sätzen als Abschnitt „Lizenzhinweis zu Abhängigkeiten“ in `README.md`: Quelltext MIT; unter welchen Bedingungen eine gebaute EXE weitergegeben werden darf. Baut ASIO nicht ohne Zusatz-SDK, `JUCE_ASIO=0` setzen und das im README und Phasenbericht nennen. Das Ergebnis geht im Phasenbericht ausdrücklich an den Nutzer.
- [ ] **Schritt 3: Test schreiben**

```cpp
TEST_CASE ("main window can be created and shown off-screen", "[app][smoke]")
{
    juce::ScopedJuceInitialiser_GUI gui;
    riffapp::MainWindow window ("Riff Forge");
    REQUIRE (window.getName() == "Riff Forge");
    REQUIRE (window.getWidth() >= 1100);
    REQUIRE (window.getHeight() >= 700);
}
```

- [ ] **Schritt 4: Rot prüfen.** `BUILD-APP` schlägt fehl, weil `MainWindow` fehlt.
- [ ] **Schritt 5: Implementieren.** `Main.cpp` mit `juce::JUCEApplication`, das ein `MainWindow` zeigt und beim Schließen beendet. `MainWindow`: Größe 1280 x 800, Mindestgröße 1100 x 700, vergrößerbar, native Titelleiste, leerer Inhalt. `README.md`: Abschnitt „Bauen“ mit `CONFIGURE`, `TEST-ALL` und dem Pfad der EXE aus dem Build-Log.
- [ ] **Schritt 6: Grün prüfen.** `BUILD-APP; TEST-APP "[smoke]"`. Dann `cmake --build --preset debug --target RiffForge`, EXE starten, Fenster erscheint und schließt sauber. `TEST-ALL` grün.
- [ ] **Schritt 7: Commit und Push.** `git commit -m "Add JUCE app skeleton, app tests and dependency licence note"`, danach Git-Ablauf Schritt 3.
