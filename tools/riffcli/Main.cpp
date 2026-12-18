#include <algorithm>
#include <charconv>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>
#include <optional>
#include <sstream>
#include <string>
#include <vector>

#include "riffcore/AsciiTab.h"
#include "riffcore/Generate.h"
#include "riffcore/GoldenCases.h"
#include "riffcore/Json.h"
#include "riffcore/MusicXml.h"
#include "riffcore/Preset.h"
#include "riffcore/RiffText.h"
#include "riffcore/Version.h"

namespace fs = std::filesystem;

namespace
{
/** Command line: positional words plus "--name value" options; names in flags take no value. */
struct Args
{
    std::vector<std::string> words;
    std::vector<std::pair<std::string, std::string>> options;
    std::string error;

    Args (int argc, char** argv, const std::vector<std::string>& known, const std::vector<std::string>& flags)
    {
        for (int i = 2; i < argc; ++i)
        {
            const std::string a = argv[i];
            if (a.rfind ("--", 0) != 0)
                words.push_back (a);
            else if (std::find (flags.begin(), flags.end(), a) != flags.end())
                options.push_back ({ a, "" });
            else if (std::find (known.begin(), known.end(), a) == known.end())
                error = "unknown option " + a;
            else if (++i < argc)
                options.push_back ({ a, argv[i] });
            else
                error = "missing value for " + a;
        }
    }
    std::optional<std::string> get (const std::string& name) const
    {
        for (const auto& [k, v] : options)
            if (k == name)
                return v;
        return std::nullopt;
    }
};

int fail (const std::string& message)
{
    std::cerr << message << "\n";
    return 2;
}

std::optional<std::string> readFile (const fs::path& file)
{
    std::ifstream in (file, std::ios::binary);
    if (! in)
        return std::nullopt;
    std::stringstream ss;
    ss << in.rdbuf();
    return ss.str();
}

std::optional<riff::Preset> readPreset (const fs::path& file, const std::optional<std::string>& sourcesFile)
{
    const fs::path sources = sourcesFile ? fs::path (*sourcesFile) : file.parent_path() / ".." / "sources.json";
    const auto sourceText = readFile (sources);
    const auto text = readFile (file);
    if (! sourceText || ! text)
    {
        std::cerr << "cannot read " << (text ? sources : file).string() << "\n";
        return std::nullopt;
    }
    std::vector<riff::LoadError> errors;
    std::optional<riff::Preset> preset;
    if (const auto reg = riff::loadSources (riff::Json::parse (*sourceText, nullptr, false), errors))
        preset = riff::loadPreset (riff::Json::parse (*text, nullptr, false), *reg, errors);
    for (const auto& e : errors)
        std::cerr << e.path << ": " << e.message << "\n";
    return preset;
}

std::optional<riff::Measured> measureFile (const fs::path& file, const riff::Params& params)
{
    const auto text = readFile (file);
    std::vector<riff::RiffTextError> errors;
    const auto r = text ? riff::parseRiffText (*text, errors) : std::nullopt;
    for (const auto& e : errors)
        std::cerr << file.string() << ":" << e.line << ": " << e.message << "\n";
    if (! r)
    {
        if (! text)
            std::cerr << "cannot read " << file.string() << "\n";
        return std::nullopt;
    }
    return riff::measureRiff (*r, params);
}

/** riffcli measure <file.rifftext> [--preset <file>] */
int measure (const Args& a)
{
    riff::Params params;
    if (const auto p = a.get ("--preset"))
    {
        const auto preset = readPreset (*p, a.get ("--sources"));
        if (! preset)
            return 1;
        params = preset->defaults;
    }
    if (a.words.size() != 1)
        return fail ("measure needs one .rifftext file");
    const auto m = measureFile (a.words[0], params);
    if (! m)
        return 1;
    for (const auto& row : riff::metricRows (m->metrics, {}))
        std::cout << row.id << "=" << row.value << "\n";
    return 0;
}

/** riffcli targets <dir> [--preset <file>]: range of the reference riffs, widened by 15 % on each side,
    with a minimum half width per metric (phase 4 plan, P4.8; PRAXIS-REF). */
int targets (const Args& a)
{
    riff::Params params;
    if (const auto p = a.get ("--preset"))
    {
        const auto preset = readPreset (*p, a.get ("--sources"));
        if (! preset)
            return 1;
        params = preset->defaults;
    }
    if (a.words.size() != 1 || ! fs::is_directory (a.words[0]))
        return fail ("targets needs one directory");
    std::vector<fs::path> files;
    for (const auto& f : fs::directory_iterator (a.words[0]))
        if (f.path().extension() == ".rifftext")
            files.push_back (f.path());
    std::sort (files.begin(), files.end());
    std::vector<std::string> ids;
    std::map<std::string, std::vector<double>> values;
    for (const auto& f : files)
    {
        const auto m = measureFile (f, params);
        if (! m)
            return 1;
        ids.clear();
        for (const auto& row : riff::metricRows (m->metrics, {}))
        {
            ids.push_back (row.id);
            values[row.id].push_back (row.value);
        }
    }
    const std::map<std::string, double> minHalf { { "lhlPerBar", 0.25 }, { "wnbd", 0.25 }, { "ioiEntropy", 0.1 },
                                                  { "pitchClassEntropy", 0.1 }, { "grooveConsistency", 0.05 },
                                                  { "playabilityCostPerNote", 1.0 } };
    for (const auto& id : ids)
    {
        const auto [lo, hi] = std::minmax_element (values[id].begin(), values[id].end());
        const double mid = (*lo + *hi) / 2;
        const double half = std::max ((*hi - *lo) * 0.65, minHalf.at (id));
        const double from = std::max (0.0, mid - half);
        const double to = id == "grooveConsistency" ? std::min (1.0, mid + half) : mid + half;
        std::printf ("%s lo=%.2f hi=%.2f\n", id.c_str(), from, to);
    }
    return 0;
}

std::optional<std::uint64_t> readSeed (const std::string& s)
{
    std::uint64_t v = 0;
    const auto r = std::from_chars (s.data(), s.data() + s.size(), v);
    if (s.empty() || r.ec != std::errc() || r.ptr != s.data() + s.size())
        return std::nullopt;
    return v;
}

/** riffcli gen: RiffText on stdout, with --explain followed by the explanation. */
int gen (const Args& a)
{
    const auto file = a.get ("--preset");
    const auto seedText = a.get ("--seed");
    if (! file || ! seedText || ! a.words.empty())
        return fail ("gen needs --preset <file> and --seed <n>");
    const auto seed = readSeed (*seedText);
    const auto pitchSeed = readSeed (a.get ("--pitch-seed").value_or (*seedText));
    if (! seed || ! pitchSeed)
        return fail ("seeds must be whole numbers >= 0");
    const std::map<std::string, riff::Mode> modes { { "coupled", riff::Mode::Coupled }, { "rhythm", riff::Mode::RhythmOnly },
                                                    { "pitch", riff::Mode::PitchOnly } };
    const auto mode = modes.find (a.get ("--mode").value_or ("coupled"));
    if (mode == modes.end())
        return fail ("--mode must be coupled, rhythm or pitch");
    const auto preset = readPreset (*file, a.get ("--sources"));
    if (! preset)
        return 1;

    riff::Json params = riff::toJson (preset->defaults);
    const auto known = riff::flatten (params);
    for (const auto& [name, value] : a.options)
    {
        if (name != "--set")
            continue;
        const auto eq = value.find ('=');
        const auto path = value.substr (0, eq);
        if (eq == std::string::npos || known.count (path) == 0)
            return fail ("unknown parameter in --set " + value);
        auto parsed = riff::Json::parse (value.substr (eq + 1), nullptr, false);
        if (parsed.is_discarded())
            parsed = value.substr (eq + 1);             // bare text, e.g. global.feel=Half
        riff::Json* node = &params;
        std::stringstream keys (path);
        for (std::string key; std::getline (keys, key, '.');)
            node = &(*node)[key];
        *node = parsed;
    }
    riff::Request request { mode->second, {}, { *seed, *pitchSeed } };
    std::vector<riff::JsonError> errors;
    if (! riff::fromJson (params, request.params, errors))
    {
        for (const auto& e : errors)
            std::cerr << e.path << ": " << e.message << "\n";
        return 1;
    }
    for (const auto& issue : riff::validate (request.params))
        std::cerr << "adjusted " << issue.path << ": " << issue.message << "\n";
    const auto result = riff::generate (request, *preset);
    std::cout << riff::printRiffText (result.riff);
    if (a.get ("--explain"))
        std::cout << riff::explanationText (result.riff.explanation);

    // Optional exports. The title names preset, mode and seed, e.g. "thrash-coupled-seed1".
    const std::string title = preset->id + "-" + mode->first + "-seed" + *seedText;
    const auto write = [&] (const char* option, const std::string& content) -> bool
    {
        const auto target = a.get (option);
        if (! target)
            return true;
        std::ofstream out (*target, std::ios::binary);
        out << content;
        if (! out)
            std::cerr << "cannot write " << *target << "\n";
        return static_cast<bool> (out);
    };
    bool ok = write ("--out-rifftext", riff::printRiffText (result.riff));
    ok = write ("--out-ascii", riff::toAsciiTab (result.riff, { 100, title })) && ok;
    ok = write ("--out-xml", riff::toMusicXml (result.riff, { title, 1 })) && ok;
    return ok ? 0 : 1;
}

/** riffcli golden: compares the golden files, or writes them with --update. */
int golden (const Args& a)
{
    const auto dir = a.get ("--dir");
    if (! dir || ! a.words.empty())
        return fail ("golden needs --dir <dir>");
    const fs::path presets = a.get ("--presets").value_or ("presets/genres");
    int differences = 0;
    for (const char* id : { "thrash", "slam", "djent" })
    {
        const auto preset = readPreset (presets / (std::string (id) + ".json"), a.get ("--sources"));
        if (! preset)
            return 1;
        for (const auto& f : riff::goldenFiles (*preset))
        {
            const auto file = fs::path (*dir) / f.name;
            if (a.get ("--update"))
            {
                std::ofstream out (file, std::ios::binary);
                out << f.content;
                if (! out)
                    return fail ("cannot write " + file.string());
                continue;
            }
            auto text = readFile (file).value_or ("");
            std::erase (text, '\r');
            if (text != f.content)
            {
                std::cout << "differs: " << f.name << "\n";
                ++differences;
            }
        }
    }
    return differences == 0 ? 0 : 1;
}
}

int main (int argc, char** argv)
{
    const std::string command = argc >= 2 ? argv[1] : "";
    if (command == "--version")
    {
        std::cout << riff::versionString() << "\n";
        return 0;
    }
    if (command == "measure" || command == "targets")
    {
        const Args a (argc, argv, { "--preset", "--sources" }, {});
        if (! a.error.empty())
            return fail (a.error);
        return command == "measure" ? measure (a) : targets (a);
    }
    if (command == "gen" || command == "golden")
    {
        const Args a (argc, argv, { "--preset", "--sources", "--seed", "--pitch-seed", "--mode", "--set", "--dir", "--presets",
                                  "--out-ascii", "--out-xml", "--out-rifftext" },
                      { "--explain", "--update" });
        if (! a.error.empty())
            return fail (a.error);
        return command == "gen" ? gen (a) : golden (a);
    }
    return fail ("Usage: riffcli --version\n"
                 "       riffcli gen --preset <file> --seed <n> [--pitch-seed <m>] [--mode coupled|rhythm|pitch]\n"
                 "                   [--set <path>=<json>]... [--explain] [--sources <file>]\n"
                 "                   [--out-ascii <file>] [--out-xml <file>] [--out-rifftext <file>]\n"
                 "       riffcli golden --dir <dir> [--update] [--presets <dir>]\n"
                 "       riffcli measure <file.rifftext> [--preset <file>]\n"
                 "       riffcli targets <dir> [--preset <file>]");
}
