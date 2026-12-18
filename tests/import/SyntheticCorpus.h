#pragma once

// Self-made test corpus for style profiles: two bands of one genre, no real tabs.

#include <filesystem>
#include <fstream>
#include <random>
#include <string>

namespace riff::test
{
namespace fs = std::filesystem;

struct TempCorpus
{
    fs::path path;
    TempCorpus()
    {
        std::random_device rd;
        path = fs::temp_directory_path() / ("riffprofile-" + std::to_string (rd()) + std::to_string (rd()));
        fs::create_directories (path);
    }
    ~TempCorpus()
    {
        std::error_code ec;
        fs::remove_all (path, ec);
    }
    void song (const std::string& genre, const std::string& band, const std::string& name, const std::string& body,
               const std::string& meta = {}) const
    {
        const auto dir = path / genre / band;
        fs::create_directories (dir);
        std::ofstream (dir / (name + ".rifftext"), std::ios::binary) << "tuning: E2 A2 D3 G3 B3 E4\nbpm: 160\n" << body;
        if (! meta.empty())
            std::ofstream (dir / (name + ".meta.json"), std::ios::binary) << meta;
    }
};

inline std::string times (const std::string& s, int n)
{
    std::string out;
    for (int i = 0; i < n; ++i)
        out += s;
    return out;
}

/** Band A: palm-muted sixteenth chugs on the low string, fret varied per song (no real tab). */
inline std::string chug (int fret)
{
    const auto f = std::to_string (fret);
    return times ("4/4 | 16:6/0m 16:6/0m 16:6/0m 16:6/" + f + "> 16:6/0m 16:6/0m 16:6/" + f + "> 16:6/0m "
                  "16:6/0m 16:6/0m 16:6/0m 16:6/" + f + "> 16:6/0m 16:6/0m 16:6/" + f + "> 16:6/0m |\n", 4)
           + times ("4/4 | 8:6/0m 8:6/1m 8:6/0m 8:6/" + f + "> 8:6/0m 8:6/1m 4:6/0m |\n", 4);
}

/** Band B: ringing open chords high up in eighths. */
inline std::string chords (int fret)
{
    const auto a = std::to_string (fret), b = std::to_string (fret + 2);
    return times ("4/4 | 4:3/" + a + "+2/" + a + "+1/0 8:3/" + b + "+2/" + a + "+1/0 8:3/" + a + "+2/" + b + "+1/0 "
                  "4:3/" + a + "+2/" + a + "+1/0 4:3/" + b + "+2/" + b + "+1/0 |\n", 4)
           + times ("4/4 | 8:4/" + a + "+3/" + a + " 8:3/" + b + " 8:2/" + a + " 8:1/0 8:4/" + b + "+3/" + a
                    + " 8:3/" + a + " 8:2/" + b + " 8:1/0 |\n", 4);
}
}
