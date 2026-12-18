#include <catch2/catch_test_macros.hpp>
#include <filesystem>
#include <fstream>

#include "../support/GenreChecks.h"
#include "export/MidiFileWriter.h"
#include "riffcore/AsciiTab.h"
#include "riffcore/MusicXml.h"
#include "riffcore/Performance.h"

using namespace riff;

TEST_CASE ("sample export files for the three presets", "[app][samples]")
{
    const std::filesystem::path dir = std::filesystem::path (RIFF_BUILD_DIR) / "samples";
    std::filesystem::create_directories (dir);
    int files = 0;
    for (const std::string id : { "thrash", "slam", "djent" })
    {
        const auto preset = test::loadGenre (id);
        const auto r = generate ({ Mode::Coupled, preset.defaults, { 1, 1 } }, preset);
        const std::string title = id + "-coupled-seed1";

        std::ofstream (dir / (id + ".txt"), std::ios::binary) << toAsciiTab (r.riff, { 100, title });
        std::ofstream (dir / (id + ".musicxml"), std::ios::binary) << toMusicXml (r.riff, { title, 1 });
        juce::String error;
        const auto perf = buildPerformance (r.riff, preset.defaults, 1, 1);
        REQUIRE (riffapp::writeMidiFile (perf, juce::File (juce::String (dir.string())).getChildFile (juce::String (id) + ".mid"), {}, error));

        for (const char* ext : { ".mid", ".musicxml", ".txt" })
        {
            const auto f = dir / (id + ext);
            INFO (f.string());
            REQUIRE (std::filesystem::exists (f));
            CHECK (std::filesystem::file_size (f) > 0);
            ++files;
        }
    }
    CHECK (files == 9);
}
