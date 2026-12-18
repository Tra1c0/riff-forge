#include <catch2/catch_test_macros.hpp>
#include <cstdlib>

#include "../support/GenreChecks.h"
#include "riffcore/AsciiTab.h"
#include "riffcore/MusicXml.h"
#include "riffcore/RiffText.h"

using namespace riff;

namespace
{
std::string readAll (const std::filesystem::path& f)
{
    std::ifstream in (f, std::ios::binary);
    REQUIRE (in.good());
    std::stringstream ss;
    ss << in.rdbuf();
    return ss.str();
}
}

TEST_CASE ("riffcli gen writes the export files the library produces", "[cli]")
{
    const auto dir = std::filesystem::temp_directory_path() / "riff-forge-cli-test";
    std::filesystem::create_directories (dir);
    const auto ascii = dir / "t.txt", xml = dir / "t.musicxml", text = dir / "t.rifftext", log = dir / "stdout.txt";
    const std::string inner = std::string ("\"") + RIFFCLI_EXE + "\" gen --preset \"" + RIFF_PRESETS_DIR
                              + "/genres/thrash.json\" --seed 1 --out-ascii \"" + ascii.string() + "\" --out-xml \"" + xml.string()
                              + "\" --out-rifftext \"" + text.string() + "\" > \"" + log.string() + "\"";
#ifdef _WIN32
    const std::string cmd = "\"" + inner + "\""; // cmd.exe strips the outer quotes of the whole command line
#else
    const std::string cmd = inner;
#endif
    REQUIRE (std::system (cmd.c_str()) == 0);

    const auto preset = test::loadGenre ("thrash");
    const auto r = generate ({ Mode::Coupled, preset.defaults, { 1, 1 } }, preset);
    const std::string title = "thrash-coupled-seed1";
    CHECK (readAll (ascii) == toAsciiTab (r.riff, { 100, title }));
    CHECK (readAll (xml) == toMusicXml (r.riff, { title, 1 }));
    CHECK (readAll (text) == printRiffText (r.riff));
    auto printed = readAll (log);           // stdout is a text stream: CR LF on Windows
    std::erase (printed, '\r');
    CHECK (printed == printRiffText (r.riff));
    std::filesystem::remove_all (dir);
}
