#include "state/Startup.h"

#include <catch2/catch_test_macros.hpp>

using namespace riffapp;

TEST_CASE ("start chooses the last preset, else the first", "[app][startup]")
{
    const juce::File presets { juce::String (RIFF_PRESETS_DIR) };
    AppSettings settings;
    Session a ([] { return std::uint64_t { 5 }; });
    settings.lastPreset = "slam";
    REQUIRE (startSession (a, presets, settings).isEmpty());
    REQUIRE (a.preset()->id == "slam");
    REQUIRE_FALSE (a.dirty());

    Session b ([] { return std::uint64_t { 5 }; });
    settings.lastPreset = "gone";
    startSession (b, presets, settings);
    REQUIRE (b.preset()->id == b.presetIds().front());
    REQUIRE (settings.lastPreset.toStdString() == b.preset()->id);
}

TEST_CASE ("start without presets gives a message and no riff", "[app][startup]")
{
    AppSettings settings;
    Session s ([] { return std::uint64_t { 5 }; });
    const auto message = startSession (s, juce::File (juce::String (RIFF_TESTS_DIR)).getChildFile ("no-such-folder"), settings);
    REQUIRE (message.contains ("sources.json"));
    REQUIRE_FALSE (s.hasRiff());
}
