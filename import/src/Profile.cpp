#include "riffimport/Profile.h"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <map>
#include <set>
#include <sstream>

#include <nlohmann/json.hpp>

#include "riffcore/RiffText.h"
#include "riffimport/Cluster.h"
#include "riffimport/Corpus.h"
#include "riffimport/Extract.h"
#include "riffimport/Features.h"

namespace fs = std::filesystem;
using json = nlohmann::json;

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

namespace
{
double clamp01 (double v)
{
    return std::clamp (v, 0.0, 1.0);
}

/** Jensen-Shannon divergence in bits; 0 when either side is empty. */
double jensenShannon (const Distribution& a, const Distribution& b)
{
    if (a.empty() || b.empty())
        return 0;
    std::set<std::string> keys;
    for (const auto& [k, v] : a.counts)
        keys.insert (k);
    for (const auto& [k, v] : b.counts)
        keys.insert (k);
    double js = 0;
    for (const auto& k : keys)
    {
        const double p = a.p (k), q = b.p (k), m = (p + q) / 2;
        if (p > 0)
            js += 0.5 * p * std::log2 (p / m);
        if (q > 0)
            js += 0.5 * q * std::log2 (q / m);
    }
    return js;
}

double qualityWeight (const std::string& q)
{
    if (q == "offiziell" || q == "geprueft")
        return 1.0;
    if (q == "community")
        return 0.7;
    if (q == "ki")
        return 0.5;
    return 0.8;
}

/** One riff family as the analysis works with it, before it lands in a BandProfile. */
struct Work
{
    ProfileRiff riff;
    RiffFeatures features;
    double weight = 1;
};

struct BandWork
{
    BandProfile profile;
    std::vector<Work> riffs;
};

std::vector<std::string> splitTokens (const std::string& key)
{
    std::vector<std::string> t;
    std::istringstream in (key);
    std::string s;
    while (in >> s)
        t.push_back (s);
    return t;
}

/** The token with its step field blanked: the first stroke of a gesture has no step inside the gesture. */
std::string blankStep (const std::string& token)
{
    const auto a = token.find (':');
    const auto b = a == std::string::npos ? a : token.find (':', a + 1);
    if (b == std::string::npos)
        return token;
    return token.substr (0, a + 1) + "-" + token.substr (b);
}

/** Gestures of a riff: every cyclic window of 2..6 tokens, once per riff. */
std::set<std::string> riffGestures (const std::vector<std::string>& tokens, int minLen, int maxLen)
{
    std::set<std::string> out;
    const int n = static_cast<int> (tokens.size());
    for (int len = minLen; len <= maxLen && len <= n; ++len)
        for (int i = 0; i < n; ++i)
        {
            std::string key = blankStep (tokens[static_cast<std::size_t> (i)]);
            for (int j = 1; j < len; ++j)
                key += " " + tokens[static_cast<std::size_t> ((i + j) % n)];
            out.insert (key);
        }
    return out;
}

/** True if the token list small occurs in big; the first token of small matches any step. */
bool containsGesture (const std::vector<std::string>& big, const std::vector<std::string>& small)
{
    if (small.size() > big.size())
        return false;
    for (std::size_t i = 0; i + small.size() <= big.size(); ++i)
    {
        bool ok = blankStep (big[i]) == small[0];
        for (std::size_t j = 1; ok && j < small.size(); ++j)
            ok = big[i + j] == small[j];
        if (ok)
            return true;
    }
    return false;
}

/** Gestures that recur in at least two songs (or two riffs when the band has one song), shorter ones that only
    ever appear inside a longer one with the same count dropped. Uses the riffs of songs below songLimit. */
std::vector<Gesture> findGestures (const std::vector<Work>& riffs, int songCount, int songLimit, const ProfileSettings& set)
{
    std::map<std::string, std::pair<int, std::set<int>>> found;
    int used = 0;
    for (const auto& w : riffs)
    {
        if (w.riff.song >= songLimit)
            continue;
        ++used;
        for (const auto& key : riffGestures (w.features.tokens, set.gestureMin, set.gestureMax))
        {
            auto& [count, songs] = found[key];
            ++count;
            songs.insert (w.riff.song);
        }
    }
    const bool oneSong = std::min (songCount, songLimit) <= 1;
    struct Cand
    {
        std::string key;
        std::vector<std::string> tokens;
        int count;
        std::set<int> songs;
    };
    std::vector<Cand> cands;
    for (auto& [key, cs] : found)
        if (oneSong ? cs.first >= 2 : cs.second.size() >= 2)
            cands.push_back ({ key, splitTokens (key), cs.first, cs.second });
    // Most telling first: count times length, then key for determinism.
    std::sort (cands.begin(), cands.end(), [] (const Cand& a, const Cand& b) {
        const auto sa = a.count * static_cast<int> (a.tokens.size()), sb = b.count * static_cast<int> (b.tokens.size());
        return sa != sb ? sa > sb : a.key < b.key;
    });
    if (cands.size() > 400)
        cands.resize (400);
    std::vector<Gesture> out;
    for (const auto& c : cands)
    {
        bool subsumed = false;
        for (const auto& o : cands)
            if (o.tokens.size() > c.tokens.size() && o.count == c.count && containsGesture (o.tokens, c.tokens))
            {
                subsumed = true;
                break;
            }
        if (subsumed)
            continue;
        Gesture g;
        g.key = c.key;
        g.text = gestureText (c.key);
        g.length = static_cast<int> (c.tokens.size());
        g.count = c.count;
        g.songs.assign (c.songs.begin(), c.songs.end());
        g.weight = used > 0 ? static_cast<double> (c.count) / used : 0.0;
        out.push_back (std::move (g));
        if (out.size() >= 60)
            break;
    }
    return out;
}

Groups rawGroups (const std::vector<Work>& riffs, int songLimit)
{
    Groups g;
    for (const auto& w : riffs)
        if (w.riff.song < songLimit)
            for (const auto& [name, d] : w.features.groups)
                g[name].merge (d, w.weight);
    return g;
}

/** Song weights: quality, then no album above the cap (songs without album count as albums of their own). */
void weighSongs (std::vector<ProfileSong>& songs, double cap)
{
    for (auto& s : songs)
        s.weight = qualityWeight (s.qualitaet);
    std::map<std::string, std::vector<std::size_t>> albums;
    for (std::size_t i = 0; i < songs.size(); ++i)
        albums[songs[i].album.empty() ? "\x01" + std::to_string (i) : songs[i].album].push_back (i);
    if (static_cast<double> (albums.size()) * cap < 1.0)
        return;     // too few albums: the cap cannot hold, leave the weights
    for (int round = 0; round < 20; ++round)
    {
        double total = 0;
        for (const auto& s : songs)
            total += s.weight;
        bool changed = false;
        for (const auto& [name, idx] : albums)
        {
            double sum = 0;
            for (const auto i : idx)
                sum += songs[i].weight;
            if (sum > cap * total * 1.0001)
            {
                // Scale so that the album holds exactly the cap of the new total.
                const double rest = total - sum;
                const double target = cap * rest / (1.0 - cap);
                for (const auto i : idx)
                    songs[i].weight *= target / sum;
                changed = true;
            }
        }
        if (! changed)
            break;
    }
}

std::vector<std::vector<double>> standardised (const std::vector<std::vector<double>>& rows)
{
    if (rows.empty())
        return rows;
    const std::size_t d = rows.front().size();
    std::vector<double> mean (d, 0), sd (d, 0);
    for (const auto& r : rows)
        for (std::size_t k = 0; k < d; ++k)
            mean[k] += r[k];
    for (auto& m : mean)
        m /= static_cast<double> (rows.size());
    for (const auto& r : rows)
        for (std::size_t k = 0; k < d; ++k)
            sd[k] += (r[k] - mean[k]) * (r[k] - mean[k]);
    for (auto& s : sd)
        s = std::sqrt (s / static_cast<double> (rows.size()));
    auto out = rows;
    for (auto& r : out)
        for (std::size_t k = 0; k < d; ++k)
            r[k] = sd[k] > 1e-9 ? (r[k] - mean[k]) / sd[k] : 0.0;
    return out;
}

double distance (const std::vector<double>& a, const std::vector<double>& b)
{
    double s = 0;
    for (std::size_t k = 0; k < a.size() && k < b.size(); ++k)
        s += (a[k] - b[k]) * (a[k] - b[k]);
    return std::sqrt (s / static_cast<double> (std::max<std::size_t> (1, a.size())));
}

/** Riff types of a band by k-medoids on the standardised vectors. */
void findTypes (BandWork& bw, const std::vector<std::vector<double>>& z, const ProfileSettings& set)
{
    auto& b = bw.profile;
    const int n = static_cast<int> (z.size());
    if (n == 0)
        return;
    DistanceMatrix d (static_cast<std::size_t> (n), std::vector<double> (static_cast<std::size_t> (n), 0.0));
    for (int i = 0; i < n; ++i)
        for (int j = i + 1; j < n; ++j)
            d[static_cast<std::size_t> (i)][static_cast<std::size_t> (j)] = d[static_cast<std::size_t> (j)][static_cast<std::size_t> (i)]
                = distance (z[static_cast<std::size_t> (i)], z[static_cast<std::size_t> (j)]);
    const int maxK = std::min (6, n / 8);
    const auto c = chooseClusters (d, std::max (1, maxK), set.bootstrapRounds, set.seed);
    b.typeStability = c.stability;
    b.types.assign (static_cast<std::size_t> (std::max (1, c.k)), {});
    for (std::size_t t = 0; t < b.types.size(); ++t)
    {
        b.types[t].name = "Art " + std::to_string (t + 1);
        b.types[t].medoid = t < c.medoids.size() ? c.medoids[t] : 0;
    }
    for (int i = 0; i < n; ++i)
    {
        const int t = i < static_cast<int> (c.assignment.size()) ? c.assignment[static_cast<std::size_t> (i)] : 0;
        b.types[static_cast<std::size_t> (t)].riffs.push_back (i);
        b.riffs[static_cast<std::size_t> (i)].type = t;
    }
    // Silhouette per type (Rousseeuw 1987): own mean distance against the nearest other type.
    for (std::size_t t = 0; t < b.types.size(); ++t)
    {
        auto& type = b.types[t];
        type.templateOnly = type.riffs.size() <= 3;
        if (b.types.size() < 2)
            continue;
        double sum = 0;
        for (const int i : type.riffs)
        {
            double a = 0, best = 1e300;
            for (const int j : type.riffs)
                a += d[static_cast<std::size_t> (i)][static_cast<std::size_t> (j)];
            a = type.riffs.size() > 1 ? a / static_cast<double> (type.riffs.size() - 1) : 0.0;
            for (std::size_t u = 0; u < b.types.size(); ++u)
            {
                if (u == t || b.types[u].riffs.empty())
                    continue;
                double m = 0;
                for (const int j : b.types[u].riffs)
                    m += d[static_cast<std::size_t> (i)][static_cast<std::size_t> (j)];
                best = std::min (best, m / static_cast<double> (b.types[u].riffs.size()));
            }
            if (type.riffs.size() > 1 && best < 1e300)
                sum += (best - a) / std::max ({ a, best, 1e-12 });
        }
        type.silhouette = type.riffs.empty() ? 0.0 : sum / static_cast<double> (type.riffs.size());
    }
}

/** Log-odds with informative Dirichlet prior (Monroe, Colaresi & Quinn 2008): the band against the other bands of
    its genre, prior from the whole genre. Counts are riff weights, so the sample size is the number of riffs. */
void findMarkers (BandProfile& b, const Groups& others, const Groups& pooled, const ProfileSettings& set)
{
    for (const auto& [group, bd] : b.raw)
    {
        const auto ot = others.find (group);
        const auto pt = pooled.find (group);
        if (ot == others.end() || pt == pooled.end() || ot->second.empty())
            continue;
        const auto& od = ot->second;
        const double ni = bd.total(), nj = od.total(), a0 = set.contrastPrior;
        std::set<std::string> keys;
        for (const auto& [k, v] : bd.counts)
            keys.insert (k);
        for (const auto& [k, v] : od.counts)
            keys.insert (k);
        for (const auto& k : keys)
        {
            // A key that is (nearly) everything in the genre cannot stand out; the odds would divide by zero.
            if (pt->second.p (k) > 0.995)
                continue;
            const double a = std::max (1e-3, a0 * pt->second.p (k));
            const double yi = bd.counts.count (k) != 0 ? bd.counts.at (k) : 0.0;
            const double yj = od.counts.count (k) != 0 ? od.counts.at (k) : 0.0;
            const double delta = std::log ((yi + a) / (ni + a0 - yi - a)) - std::log ((yj + a) / (nj + a0 - yj - a));
            const double z = delta / std::sqrt (1.0 / (yi + a) + 1.0 / (yj + a));
            const double bs = bd.p (k), os = od.p (k);
            if (! std::isfinite (z) || std::abs (z) < set.markerZ || std::max (bs, os) < 0.03)
                continue;
            Marker m;
            m.group = group;
            m.key = k;
            m.z = z;
            m.bandShare = bs;
            m.genreShare = os;
            if (const auto src = bd.sources.find (k); src != bd.sources.end())
            {
                std::vector<std::pair<double, int>> by;
                for (const auto& [s, w] : src->second)
                    by.push_back ({ -w, s });
                std::sort (by.begin(), by.end());
                for (std::size_t i = 0; i < by.size() && i < 5; ++i)
                    m.songs.push_back (by[i].second);
            }
            m.text = groupName (group) + ": " + keyName (group, k) + (z > 0 ? " deutlich öfter" : " deutlich seltener")
                     + " als bei den anderen Bands";
            b.markers.push_back (std::move (m));
        }
    }
    std::sort (b.markers.begin(), b.markers.end(), [] (const Marker& x, const Marker& y) {
        return std::abs (x.z) != std::abs (y.z) ? std::abs (x.z) > std::abs (y.z) : x.group + x.key < y.group + y.key;
    });
    if (b.markers.size() > 25)
        b.markers.resize (25);
}

/** Weighted mean of a feature over the band's riffs. */
double meanFeature (const std::vector<Work>& riffs, std::size_t k)
{
    double s = 0, w = 0;
    for (const auto& r : riffs)
        if (k < r.riff.vector.size())
        {
            s += r.riff.vector[k] * r.weight;
            w += r.weight;
        }
    return w > 0 ? s / w : 0.0;
}

/** Rough axes from the feature means: starting formulas, to be checked by ear. */
Axes findAxes (const std::vector<Work>& riffs, const Groups& smoothed)
{
    Axes a;
    if (riffs.empty())
        return a;
    const auto f = [&] (std::size_t k) { return meanFeature (riffs, k); };
    const double density = f (0), wnbd = f (1), pm = f (3), accent = f (4), legato = f (6), reg = f (9), open = f (10),
                 tuplet = f (12), poly = f (15), shift = f (16), span = f (17), bpm = f (18), fx = f (19);
    double major = 0.5;
    if (const auto it = smoothed.find ("tonklasse"); it != smoothed.end())
    {
        const auto& d = it->second;
        const double maj = d.p ("4") + d.p ("9") + d.p ("11"), min = d.p ("3") + d.p ("8") + d.p ("10");
        if (maj + min > 0)
            major = maj / (maj + min);
    }
    double change = 0;
    if (const auto it = smoothed.find ("taktwechsel"); it != smoothed.end())
        change = it->second.p ("wechselnd");
    a.hell = clamp01 (0.6 * clamp01 ((reg - 5) / 20) + 0.25 * open + 0.15 * major);
    a.energie = clamp01 (0.35 * clamp01 (density / 4) + 0.2 * pm + 0.15 * clamp01 (accent * 2) + 0.3 * clamp01 ((bpm - 60) / 160));
    a.verschachtelt = clamp01 (0.35 * clamp01 (wnbd / 4) + 0.2 * clamp01 (tuplet * 3) + 0.25 * poly + 0.2 * change);
    a.schwer = clamp01 (0.4 * clamp01 (density * bpm / 60 / 12) + 0.2 * clamp01 (span / 5) + 0.2 * clamp01 (shift / 5)
                        + 0.2 * clamp01 ((legato + fx) * 2));
    return a;
}

void findSaturation (BandWork& bw, const ProfileSettings& set)
{
    auto& b = bw.profile;
    const int songs = static_cast<int> (b.songs.size());
    if (songs < 3)
        return;
    const int step = songs >= 10 ? 5 : std::max (1, songs / 3);
    Groups prev;
    std::set<std::string> prevGestures;
    for (int n = step;; n = std::min (songs, n + step))
    {
        const auto cur = rawGroups (bw.riffs, n);
        std::set<std::string> gest;
        for (const auto& g : findGestures (bw.riffs, songs, n, set))
            gest.insert (g.key);
        SaturationPoint p;
        p.songs = n;
        if (! prev.empty())
        {
            double sum = 0;
            int count = 0;
            for (const auto& [name, d] : cur)
                if (const auto it = prev.find (name); it != prev.end())
                {
                    sum += jensenShannon (it->second, d);
                    ++count;
                }
            p.divergence = count > 0 ? sum / count : 0.0;
            for (const auto& k : gest)
                p.newGestures += prevGestures.count (k) == 0 ? 1 : 0;
        }
        else
            p.newGestures = static_cast<int> (gest.size());
        b.saturation.push_back (p);
        prev = cur;
        prevGestures = gest;
        if (n >= songs)
            break;
    }
}

std::string readText (const fs::path& p)
{
    std::ifstream in (p, std::ios::binary);
    std::ostringstream s;
    s << in.rdbuf();
    return s.str();
}
}

std::vector<InputSong> readCorpusInput (const fs::path& corpusRoot, std::vector<std::string>& warnings)
{
    std::vector<InputSong> out;
    const auto indexText = readText (corpusRoot / "index.json");
    const auto index = json::parse (indexText, nullptr, false);
    if (indexText.empty() || index.is_discarded() || ! index.contains ("songs") || ! index["songs"].is_array())
    {
        warnings.push_back ("Kein lesbares index.json im Korpus: erst „riffimport korpus“ laufen lassen");
        return out;
    }
    for (const auto& s : index["songs"])
    {
        InputSong in;
        in.path = s.value ("pfad", std::string());
        in.genre = s.value ("genre", std::string());
        in.band = s.value ("band", std::string());
        in.titel = s.value ("titel", std::string());
        in.album = s.value ("album", std::string());
        in.qualitaet = s.value ("qualitaet", std::string ("unbekannt"));
        if (! s.value ("duplikatVon", std::string()).empty())
            in.skip = "Duplikat";
        else if (s.value ("cover", false))
            in.skip = "Cover";
        else if (s.value ("spur", std::string ("rhythmus")) == "lead")
            in.skip = "Lead-Spur";
        if (in.skip.empty())
        {
            in.rifftext = readText (corpusRoot / riff::import::pathFromUtf8 (in.path));
            if (s.contains ("abschnitte") && s["abschnitte"].is_array())
                for (const auto& a : s["abschnitte"])
                    if (a.is_object())
                        in.sections.push_back ({ a.value ("name", std::string()), a.value ("takt", 1) });
        }
        out.push_back (std::move (in));
    }
    return out;
}

StyleProfile buildProfile (const fs::path& corpusRoot, const ProfileSettings& set)
{
    std::vector<std::string> warnings;
    const auto input = readCorpusInput (corpusRoot, warnings);
    auto prof = buildProfileFrom (input, set);
    prof.warnings.insert (prof.warnings.begin(), warnings.begin(), warnings.end());
    return prof;
}

StyleProfile buildProfileFrom (const std::vector<InputSong>& input, const ProfileSettings& set)
{
    StyleProfile prof;
    prof.settings = set;
    prof.featureNames = featureNames();
    if (input.empty())
        return prof;

    std::ostringstream hashInput;
    hashInput << "v" << prof.version << " k" << set.shrinkK << " a" << set.albumCap << " g" << set.gestureMin << "-"
              << set.gestureMax << " p" << set.contrastPrior << " z" << set.markerZ << " b" << set.bootstrapRounds
              << " s" << set.seed << "\n";

    std::map<std::pair<std::string, std::string>, BandWork> bands;
    std::map<std::pair<std::string, std::string>, std::map<std::string, int>> skipped;
    for (const auto& in : input)
    {
        auto& bw = bands[{ in.genre, in.band }];
        bw.profile.genre = in.genre;
        bw.profile.band = in.band;
        if (! in.skip.empty())
        {
            ++skipped[{ in.genre, in.band }][in.skip];
            continue;
        }
        std::vector<RiffTextError> errs;
        const auto song = parseRiffText (in.rifftext, errs);
        if (! song)
        {
            prof.warnings.push_back (in.path + ": Rifftext nicht lesbar, Song ausgelassen");
            continue;
        }
        hashInput << in.path << " " << riff::import::hashHex (in.rifftext) << " " << in.qualitaet << " " << in.album;
        for (const auto& sec : in.sections)
            hashInput << " " << sec.firstBar << ":" << sec.name;
        hashInput << "\n";

        ProfileSong ps;
        ps.path = in.path;
        ps.titel = in.titel;
        ps.album = in.album;
        ps.qualitaet = in.qualitaet;
        const int songIndex = static_cast<int> (bw.profile.songs.size());
        const auto ex = riff::import::extractParts (*song, in.sections);
        for (const auto& part : ex.parts)
        {
            if (part.kind != riff::import::PartKind::Riff)
                continue;
            Work w;
            int plays = 0;
            for (const auto& o : part.occurrences)
                plays += o.repeats;
            w.riff.song = songIndex;
            w.riff.firstBar = part.firstBar;
            w.riff.barCount = part.barCount;
            w.riff.section = part.section;
            w.riff.plays = plays;
            w.riff.rifftext = printRiffText (part.riff, false);
            w.features = measureRiff (part.riff, part.barAligned, plays, songIndex);
            w.riff.vector = w.features.vector;
            bw.riffs.push_back (std::move (w));
            ++ps.riffs;
        }
        bw.profile.songs.push_back (ps);
    }
    prof.hash = riff::import::hashHex (hashInput.str());

    // Weights: songs by quality and album cap, riffs share their song's weight, scaled back to riff units.
    for (auto& [key, bw] : bands)
    {
        auto& b = bw.profile;
        weighSongs (b.songs, set.albumCap);
        int withRiffs = 0;
        for (const auto& s : b.songs)
            withRiffs += s.riffs > 0 ? 1 : 0;
        const double avg = withRiffs > 0 ? static_cast<double> (bw.riffs.size()) / withRiffs : 0.0;
        for (auto& w : bw.riffs)
        {
            const auto& s = b.songs[static_cast<std::size_t> (w.riff.song)];
            w.weight = s.weight * avg / std::max (1, s.riffs);
        }
        b.raw = rawGroups (bw.riffs, static_cast<int> (b.songs.size()));
        for (const auto& w : bw.riffs)
            b.riffs.push_back (w.riff);
        b.gestures = findGestures (bw.riffs, static_cast<int> (b.songs.size()), static_cast<int> (b.songs.size()), set);

        // Unknown: groups that more than half of the riffs cannot tell.
        std::map<std::string, int> unknown;
        for (const auto& w : bw.riffs)
            for (const auto& u : w.features.unknown)
                ++unknown[u];
        for (const auto& [g, c] : unknown)
            if (2 * c > static_cast<int> (bw.riffs.size()))
                b.unknown.push_back (g);

        for (const auto& [why, c] : skipped[key])
            b.notes.push_back (std::to_string (c) + " Song(s) nicht gezählt: " + why);
        if (b.songs.size() < 10)
            b.notes.push_back ("Nur " + std::to_string (b.songs.size()) + " Song(s): Profil noch unsicher (Ziel 10 bis 15)");
        if (bw.riffs.size() < 16)
            b.notes.push_back ("Unter 16 Riffs: keine Aufteilung in Riff-Arten");
        b.notes.push_back ("Achsen sind Startformeln aus den Merkmalen, nach Gehör zu prüfen");
        findSaturation (bw, set);
    }

    // Genres: pooled counts with every band weighted equally, then smoothing, markers, types, separability.
    std::map<std::string, std::vector<BandWork*>> byGenre;
    for (auto& [key, bw] : bands)
        byGenre[key.first].push_back (&bw);
    for (auto& [genre, list] : byGenre)
    {
        GenreProfile gp;
        gp.genre = genre;
        int offset = 0;
        std::vector<Groups> bandShares;
        for (auto* bw : list)
        {
            Groups shifted;
            for (const auto& [name, d] : bw->profile.raw)
            {
                Distribution s;
                for (const auto& [k, v] : d.counts)
                    s.counts[k] = v;
                for (const auto& [k, songs] : d.sources)
                    for (const auto& [i, w] : songs)
                        s.sources[k][i + offset] = w;
                const double t = d.total();
                if (t > 0)
                    gp.pooled[name].merge (s, 1.0 / t);
            }
            offset += static_cast<int> (bw->profile.songs.size());
        }

        // Standardise all riff vectors of the genre together, so that types and separability share a scale.
        std::vector<std::vector<double>> rows;
        for (auto* bw : list)
            for (const auto& w : bw->riffs)
                rows.push_back (w.riff.vector);
        const auto z = standardised (rows);
        std::size_t row = 0;
        std::vector<std::vector<std::vector<double>>> bandZ;
        for (auto* bw : list)
        {
            bandZ.emplace_back (z.begin() + static_cast<std::ptrdiff_t> (row),
                                z.begin() + static_cast<std::ptrdiff_t> (row + bw->riffs.size()));
            row += bw->riffs.size();
        }

        for (std::size_t bi = 0; bi < list.size(); ++bi)
        {
            auto& bw = *list[bi];
            auto& b = bw.profile;
            // Shrinkage toward the genre: weight n / (n + k), n = riffs with data in the group.
            for (const auto& [name, pd] : gp.pooled)
            {
                int n = 0;
                for (const auto& w : bw.riffs)
                    n += w.features.groups.count (name) != 0 ? 1 : 0;
                const double wb = n / (n + set.shrinkK);
                b.bandWeight[name] = wb;
                Distribution s;
                std::set<std::string> keys;
                for (const auto& [k, v] : pd.counts)
                    keys.insert (k);
                const auto own = b.raw.find (name);
                if (own != b.raw.end())
                    for (const auto& [k, v] : own->second.counts)
                        keys.insert (k);
                for (const auto& k : keys)
                {
                    const double bp = own != b.raw.end() ? own->second.p (k) : 0.0;
                    s.counts[k] = wb * bp + (1 - wb) * pd.p (k);
                }
                if (own != b.raw.end())
                    s.sources = own->second.sources;
                b.smoothed[name] = s;
            }

            if (list.size() > 1)
            {
                Groups others;
                for (std::size_t o = 0; o < list.size(); ++o)
                    if (o != bi)
                        for (const auto& [name, d] : list[o]->profile.raw)
                            others[name].merge (d);
                findMarkers (b, others, gp.pooled, set);
            }
            else
                b.notes.push_back ("Einzige Band im Genre: keine Kennzeichen gegenüber dem Genre möglich");

            if (bw.riffs.size() >= 16)
                findTypes (bw, bandZ[bi], set);
            else if (! bw.riffs.empty())
            {
                RiffType t;
                t.name = "Art 1";
                t.medoid = 0;
                for (std::size_t i = 0; i < bw.riffs.size(); ++i)
                {
                    t.riffs.push_back (static_cast<int> (i));
                    b.riffs[i].type = 0;
                }
                t.templateOnly = bw.riffs.size() <= 3;
                b.types.push_back (t);
                b.typeStability = 1;
            }
            b.axes = findAxes (bw.riffs, b.smoothed);
        }

        // Separability: each song (mean of its riffs) to the nearest band centre built without it.
        if (list.size() > 1)
        {
            struct SongVec
            {
                std::size_t band;
                std::vector<double> v;
            };
            std::vector<SongVec> songsV;
            std::map<std::size_t, int> perBand;
            for (std::size_t bi = 0; bi < list.size(); ++bi)
            {
                const auto& riffs = list[bi]->riffs;
                std::map<int, std::pair<std::vector<double>, double>> acc;
                for (std::size_t r = 0; r < riffs.size(); ++r)
                {
                    auto& [v, w] = acc[riffs[r].riff.song];
                    v.resize (bandZ[bi][r].size(), 0.0);
                    for (std::size_t k = 0; k < v.size(); ++k)
                        v[k] += bandZ[bi][r][k] * riffs[r].weight;
                    w += riffs[r].weight;
                }
                for (auto& [song, vw] : acc)
                {
                    for (auto& x : vw.first)
                        x /= std::max (vw.second, 1e-12);
                    songsV.push_back ({ bi, vw.first });
                    ++perBand[bi];
                }
            }
            int correct = 0, tested = 0, largest = 0;
            for (const auto& [bi, c] : perBand)
                if (c >= 2)
                    largest = std::max (largest, c);
            for (std::size_t s = 0; s < songsV.size(); ++s)
            {
                // A song whose band has no other song cannot be found again; it does not count.
                if (perBand[songsV[s].band] < 2)
                    continue;
                double best = 1e300;
                std::size_t bestBand = list.size();
                for (std::size_t bi = 0; bi < list.size(); ++bi)
                {
                    std::vector<double> centre;
                    int count = 0;
                    for (std::size_t o = 0; o < songsV.size(); ++o)
                        if (o != s && songsV[o].band == bi)
                        {
                            centre.resize (songsV[o].v.size(), 0.0);
                            for (std::size_t k = 0; k < centre.size(); ++k)
                                centre[k] += songsV[o].v[k];
                            ++count;
                        }
                    if (count == 0)
                        continue;
                    for (auto& x : centre)
                        x /= count;
                    const double dd = distance (songsV[s].v, centre);
                    if (dd < best)
                    {
                        best = dd;
                        bestBand = bi;
                    }
                }
                ++tested;
                correct += bestBand == songsV[s].band ? 1 : 0;
            }
            if (tested > 0 && largest < tested)
            {
                gp.separability = static_cast<double> (correct) / tested;
                gp.chance = static_cast<double> (largest) / tested;
                if (gp.separability <= gp.chance + 0.1)
                    prof.warnings.push_back ("Genre " + genre + ": Bands in den Tabs kaum unterscheidbar ("
                                             + std::to_string (static_cast<int> (std::lround (gp.separability * 100))) + " % richtig, Raten "
                                             + std::to_string (static_cast<int> (std::lround (gp.chance * 100)))
                                             + " %). Mehr Songs oder Bands zusammenfassen.");
            }
        }

        for (auto* bw : list)
            gp.bands.push_back (std::move (bw->profile));
        prof.genres.push_back (std::move (gp));
    }
    return prof;
}
}
