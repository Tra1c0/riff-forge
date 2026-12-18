#include <algorithm>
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

#include "riffcore/Generate.h"
#include "riffcore/Json.h"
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
    return fail ("Usage: riffcli --version\n"
                 "       riffcli measure <file.rifftext> [--preset <file>]\n"
                 "       riffcli targets <dir> [--preset <file>]");
}
