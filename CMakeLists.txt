cmake_minimum_required(VERSION 4.2)

project(RiffForge VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
# Static runtime: the app runs without a separately installed VC++ redistributable.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

include(cmake/Dependencies.cmake)

# ---------------------------------------------------------------------------
# riffcore: plain C++, no JUCE.
add_library(riffcore STATIC
    core/src/Version.cpp
    core/src/Rng.cpp
    core/src/Time.cpp
    core/src/Model.cpp
    core/src/Params.cpp
    core/src/Json.cpp
    core/src/Legacy.cpp
    core/src/RiffText.cpp
    core/src/Cells.cpp
    core/src/Preset.cpp
    core/src/MetricWeights.cpp
    core/src/RhythmMetrics.cpp
    core/src/Euclid.cpp
    core/src/Steer.cpp
    core/src/Ops.cpp
    core/src/RiffTypes.cpp
    core/src/Polymeter.cpp
    core/src/Form.cpp
    core/src/Scales.cpp
    core/src/PitchCell.cpp
    core/src/PitchAssign.cpp
    core/src/Fretboard.cpp
    core/src/Playability.cpp
    core/src/Technique.cpp
    core/src/Metrics.cpp
    core/src/Generate.cpp
    core/src/Recipe.cpp
    core/src/Drums.cpp
    core/src/GoldenCases.cpp
    core/src/Spelling.cpp
    core/src/Performance.cpp
    core/src/AsciiTab.cpp
    core/src/MusicXml.cpp)

target_include_directories(riffcore PUBLIC core/include)
target_link_libraries(riffcore PUBLIC nlohmann_json::nlohmann_json)
target_compile_features(riffcore PUBLIC cxx_std_20)
if (MSVC)
    target_compile_options(riffcore PRIVATE /W4 /permissive- /utf-8)
endif()

# ---------------------------------------------------------------------------
# riffimport: reading tabs from PDF (and later Guitar Pro, MusicXML), no JUCE.
add_library(riffimport STATIC
    import/src/Pdf.cpp
    import/src/Extract.cpp
    import/src/Songsterr.cpp
    import/src/Corpus.cpp
    import/src/Features.cpp
    import/src/Profile.cpp
    import/src/Cluster.cpp
    import/src/ProfileIo.cpp
    import/src/StyleGenerate.cpp
    import/src/Evaluate.cpp
    import/src/EvalReport.cpp)
target_include_directories(riffimport PUBLIC import/include)
target_link_libraries(riffimport PUBLIC riffcore PRIVATE miniz)
if (MSVC)
    target_compile_options(riffimport PRIVATE /W4 /permissive- /utf-8)
endif()

# riffimport tool: Songsterr PDF to .rifftext plus a check list.
add_executable(riffimport-cli tools/riffimport/Main.cpp)
set_target_properties(riffimport-cli PROPERTIES OUTPUT_NAME riffimport)
target_link_libraries(riffimport-cli PRIVATE riffimport)
if (MSVC)
    target_compile_options(riffimport-cli PRIVATE /W4 /permissive- /utf-8)
endif()

# ---------------------------------------------------------------------------
# riffcli: console tool, no JUCE.
add_executable(riffcli tools/riffcli/Main.cpp)
target_link_libraries(riffcli PRIVATE riffcore)
if (MSVC)
    target_compile_options(riffcli PRIVATE /W4 /permissive- /utf-8)
endif()

# ---------------------------------------------------------------------------
# App: JUCE layer. "riffapp" holds all app sources except Main.cpp, shared by
# the app and the app tests.
add_library(riffapp INTERFACE)

target_sources(riffapp
    INTERFACE
        app/src/MainWindow.cpp
        app/src/audio/StringVoice.cpp
        app/src/audio/GuitarSynth.cpp
        app/src/audio/Space.cpp
        app/src/audio/DrumSynth.cpp
        app/src/audio/Scheduler.cpp
        app/src/audio/Sequencer.cpp
        app/src/audio/AudioEngine.cpp
        app/src/export/MidiFileWriter.cpp
        app/src/export/ProjectFiles.cpp
        app/src/state/Session.cpp
        app/src/state/ParamTable.cpp
        app/src/state/ExplainText.cpp
        app/src/state/Settings.cpp
        app/src/state/Startup.cpp
        app/src/state/TabImport.cpp
        app/src/state/ListeningTest.cpp
        app/src/ui/Look.cpp
        app/src/ui/Widgets.cpp
        app/src/ui/HintLine.cpp
        app/src/ui/TopBar.cpp
        app/src/ui/ParamControls.cpp
        app/src/ui/ParamPanel.cpp
        app/src/ui/StylePanel.cpp
        app/src/ui/ListeningTestView.cpp
        app/src/ui/TabLayout.cpp
        app/src/ui/TabView.cpp
        app/src/ui/Dialogs.cpp
        app/src/ui/InfoPanel.cpp
        app/src/ui/BottomBar.cpp
        app/src/ui/MidiDragButton.cpp
        app/src/ui/MainComponent.cpp)

target_include_directories(riffapp INTERFACE app/src)

target_compile_definitions(riffapp
    INTERFACE
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_ASIO=1)

target_link_libraries(riffapp
    INTERFACE
        riffcore
        riffimport
        juce::juce_audio_utils
        juce::juce_dsp
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags)

juce_add_gui_app(RiffForge
    PRODUCT_NAME "Riff Forge"
    COMPANY_NAME "riff-forge")

target_sources(RiffForge PRIVATE app/src/Main.cpp)
target_link_libraries(RiffForge PRIVATE riffapp)
# The app reads its presets from the folder next to the EXE.
add_custom_command(TARGET RiffForge POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory "${CMAKE_CURRENT_SOURCE_DIR}/presets" "$<TARGET_FILE_DIR:RiffForge>/presets"
    VERBATIM)

# ---------------------------------------------------------------------------
# Tests
enable_testing()
include(${catch2_SOURCE_DIR}/extras/Catch.cmake)

add_executable(RiffCoreTests
    tests/support/NoCrtDialogs.cpp
    tests/import/PdfTests.cpp
    tests/import/SongsterrTests.cpp
    tests/import/ExtractTests.cpp
    tests/import/CorpusTests.cpp
    tests/import/FeaturesTests.cpp
    tests/import/ProfileTests.cpp
    tests/import/ClusterTests.cpp
    tests/import/ProfileIoTests.cpp
    tests/import/StyleGenerateTests.cpp
    tests/import/EvaluateTests.cpp
    tests/import/EvalReportTests.cpp
    tests/import/CliArgsTests.cpp
    tests/core/SmokeTests.cpp
    tests/core/RngTests.cpp
    tests/core/TimeTests.cpp
    tests/core/ModelTests.cpp
    tests/core/ParamsTests.cpp
    tests/core/JsonTests.cpp
    tests/core/LegacyTests.cpp
    tests/core/RiffTextTests.cpp
    tests/core/PresetTests.cpp
    tests/core/MetricWeightsTests.cpp
    tests/core/RhythmMetricsTests.cpp
    tests/core/EuclidTests.cpp
    tests/core/CellsTests.cpp
    tests/core/SteerTests.cpp
    tests/core/RhythmOpsTests.cpp
    tests/core/RiffTypesTests.cpp
    tests/core/PolymeterTests.cpp
    tests/core/FormTests.cpp
    tests/core/ScalesTests.cpp
    tests/core/PitchCellTests.cpp
    tests/core/PitchOpsTests.cpp
    tests/core/PitchAssignTests.cpp
    tests/core/FretboardTests.cpp
    tests/core/PlayabilityTests.cpp
    tests/core/TechniqueTests.cpp
    tests/core/MetricsTests.cpp
    tests/core/GenerateTests.cpp
    tests/core/GeneratePropertyTests.cpp
    tests/core/RegenerateTests.cpp
    tests/core/RecipeTests.cpp
    tests/core/DrumsTests.cpp
    tests/core/PresetThrashTests.cpp
    tests/core/PresetSlamTests.cpp
    tests/core/PresetDjentTests.cpp
    tests/core/ReferenceTests.cpp
    tests/core/GoldenTests.cpp
    tests/core/ExtensibilityTests.cpp
    tests/core/SpellingTests.cpp
    tests/core/PerformanceTests.cpp
    tests/core/AsciiTabTests.cpp
    tests/core/MusicXmlTests.cpp
    tests/core/CliTests.cpp)

target_compile_definitions(RiffCoreTests PRIVATE
    RIFF_PRESETS_DIR="${CMAKE_CURRENT_SOURCE_DIR}/presets"
    RIFF_TESTS_DIR="${CMAKE_CURRENT_SOURCE_DIR}/tests"
    RIFFCLI_EXE="$<TARGET_FILE:riffcli>")
add_dependencies(RiffCoreTests riffcli)
target_link_libraries(RiffCoreTests PRIVATE riffcore riffimport miniz Catch2::Catch2WithMain)
target_include_directories(RiffCoreTests PRIVATE tools/riffimport)
if (MSVC)
    target_compile_options(RiffCoreTests PRIVATE /W4 /permissive- /utf-8)
endif()
catch_discover_tests(RiffCoreTests DISCOVERY_MODE PRE_TEST)
add_executable(RiffAppTests
    tests/support/NoCrtDialogs.cpp
    tests/app/AppSmokeTests.cpp
    tests/app/StringVoiceTests.cpp
    tests/app/GuitarSynthTests.cpp
    tests/app/SpaceTests.cpp
    tests/app/DrumSynthTests.cpp
    tests/app/SchedulerTests.cpp
    tests/app/SequencerTests.cpp
    tests/app/AudioEngineTests.cpp
    tests/app/AudioSamplesTests.cpp
    tests/app/MusicXmlParseTests.cpp
    tests/app/MidiFileWriterTests.cpp
    tests/app/ExportSamplesTests.cpp
    tests/app/SessionTests.cpp
    tests/app/ParamTableTests.cpp
    tests/app/ExplainTextTests.cpp
    tests/app/SettingsTests.cpp
    tests/app/StartupTests.cpp
    tests/app/MainComponentTests.cpp
    tests/app/ParamPanelTests.cpp
    tests/app/TabLayoutTests.cpp
    tests/app/StyleProfileTests.cpp
    tests/app/ListeningTestTests.cpp
    tests/app/TabViewTests.cpp
    tests/app/InfoPanelTests.cpp
    tests/app/FileActionsTests.cpp
    tests/app/TabImportTests.cpp
    tests/app/LookTests.cpp
    tests/app/ScreenshotTests.cpp)
target_compile_definitions(RiffAppTests PRIVATE
    RIFF_PRESETS_DIR="${CMAKE_CURRENT_SOURCE_DIR}/presets"
    RIFF_TESTS_DIR="${CMAKE_CURRENT_SOURCE_DIR}/tests"
    RIFF_BUILD_DIR="${CMAKE_BINARY_DIR}")
target_include_directories(RiffAppTests PRIVATE tests)
target_link_libraries(RiffAppTests PRIVATE riffapp Catch2::Catch2WithMain)
catch_discover_tests(RiffAppTests DISCOVERY_MODE PRE_TEST)