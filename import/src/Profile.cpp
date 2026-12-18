#include "riffimport/Profile.h"

namespace riff::style
{
void Distribution::add (const std::string& key, double weight, int song)
{
    counts[key] += weight;
    if (song >= 0)
        sources[key][song] += weight;
}

void Distribution::merge (const Distribution& other, double scale)
{
    for (const auto& [k, v] : other.counts)
        counts[k] += v * scale;
    for (const auto& [k, songs] : other.sources)
        for (const auto& [s, w] : songs)
            sources[k][s] += w * scale;
}

double Distribution::total() const
{
    double t = 0;
    for (const auto& [k, v] : counts)
        t += v;
    return t;
}

double Distribution::p (const std::string& key) const
{
    const double t = total();
    const auto it = counts.find (key);
    return t > 0 && it != counts.end() ? it->second / t : 0.0;
}

StyleProfile buildProfile (const std::filesystem::path&, const ProfileSettings& settings)
{
    StyleProfile p;     // filled in by the analysis (work in progress)
    p.settings = settings;
    return p;
}
}
