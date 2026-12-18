#include "riffimport/Evaluate.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <set>
#include <tuple>

#include "riffcore/RiffText.h"
#include "riffimport/Extract.h"
#include "riffimport/Features.h"

namespace riff::style
{
namespace
{
/** Features of the riff families of one song, as the profile measures them. */
std::vector<RiffFeatures> songRiffs (const InputSong& in)
{
    std::vector<RiffFeatures> out;
    std::vector<RiffTextError> errs;
    const auto song = parseRiffText (in.rifftext, errs);
    if (! song)
        return out;
    for (const auto& part : riff::import::extractParts (*song, in.sections).parts)
    {
        if (part.kind != riff::import::PartKind::Riff)
            continue;
        int plays = 0;
        for (const auto& o : part.occurrences)
            plays += o.repeats;
        out.push_back (measureRiff (part.riff, part.barAligned, plays, -1));
    }
    return out;
}

/** Gaussian kernel density of a sample on a grid; bandwidth by Silverman's rule with a floor. */
std::vector<double> density (const std::vector<double>& xs, const std::vector<double>& grid, double h)
{
    std::vector<double> d (grid.size(), 0.0);
    if (xs.empty())
        return d;
    for (std::size_t g = 0; g < grid.size(); ++g)
    {
        double s = 0;
        for (const double x : xs)
        {
            const double u = (grid[g] - x) / h;
            s += std::exp (-0.5 * u * u);
        }
        d[g] = s;
    }
    double total = 0;
    for (const double v : d)
        total += v;
    if (total > 0)
        for (auto& v : d)
            v /= total;
    return d;
}

double spread (const std::vector<double>& xs)
{
    if (xs.size() < 2)
        return 0;
    double m = 0, s = 0;
    for (const double x : xs)
        m += x;
    m /= static_cast<double> (xs.size());
    for (const double x : xs)
        s += (x - m) * (x - m);
    return std::sqrt (s / static_cast<double> (xs.size() - 1));
}

/** Overlapping area and symmetrised KL divergence of two samples (MGEval measures, here on the feature values
    themselves rather than on intra-/inter-set distances). */
std::pair<double, double> compareSamples (const std::vector<double>& a, const std::vector<double>& b)
{
    if (a.empty() || b.empty())
        return { 0.0, 0.0 };
    std::vector<double> all (a);
    all.insert (all.end(), b.begin(), b.end());
    const auto [lo, hi] = std::minmax_element (all.begin(), all.end());
    const double range = *hi - *lo;
    const double n = static_cast<double> (all.size());
    const double h = std::max ({ 1.06 * spread (all) * std::pow (n, -0.2), 0.02 * range, 1e-3 });
    std::vector<double> grid;
    const int points = 200;
    for (int i = 0; i < points; ++i)
        grid.push_back (*lo - 3 * h + (range + 6 * h) * i / (points - 1));
    const auto da = density (a, grid, h), db = density (b, grid, h);
    double oa = 0, kl = 0;
    for (std::size_t i = 0; i < grid.size(); ++i)
    {
        oa += std::min (da[i], db[i]);
        const double p = std::max (da[i], 1e-9), q = std::max (db[i], 1e-9);
        kl += p * std::log (p / q) + q * std::log (q / p);
    }
    return { std::clamp (oa, 0.0, 1.0), std::max (0.0, kl) };
}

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

Groups pooled (const std::vector<RiffFeatures>& riffs)
{
    Groups g;
    for (const auto& r : riffs)
        for (const auto& [name, d] : r.groups)
            g[name].merge (d);
    return g;
}

struct Scale
{
    std::vector<double> mean, sd;

    explicit Scale (const std::vector<const RiffFeatures*>& riffs)
    {
        const auto dims = featureNames().size();
        mean.assign (dims, 0.0);
        sd.assign (dims, 1.0);
        if (riffs.empty())
            return;
        for (const auto* r : riffs)
            for (std::size_t k = 0; k < dims; ++k)
                mean[k] += r->vector[k];
        for (auto& m : mean)
            m /= static_cast<double> (riffs.size());
        for (std::size_t k = 0; k < dims; ++k)
        {
            double s = 0;
            for (const auto* r : riffs)
                s += (r->vector[k] - mean[k]) * (r->vector[k] - mean[k]);
            s = std::sqrt (s / static_cast<double> (riffs.size()));
            sd[k] = s > 1e-9 ? s : 1.0;
        }
    }

    double distance (const std::vector<double>& a, const std::vector<double>& b) const
    {
        double s = 0;
        for (std::size_t k = 0; k < sd.size() && k < a.size() && k < b.size(); ++k)
        {
            const double d = (a[k] - b[k]) / sd[k];
            s += d * d;
        }
        return std::sqrt (s / static_cast<double> (std::max<std::size_t> (1, sd.size())));
    }
};

double meanPairDistance (const std::vector<const RiffFeatures*>& rs, const Scale& sc)
{
    double s = 0;
    int n = 0;
    for (std::size_t i = 0; i < rs.size(); ++i)
        for (std::size_t j = i + 1; j < rs.size(); ++j)
        {
            s += sc.distance (rs[i]->vector, rs[j]->vector);
            ++n;
        }
    return n > 0 ? s / n : 0.0;
}

std::string pct (double v)
{
    return std::to_string (static_cast<int> (std::lround (v * 100))) + " %";
}

std::vector<const RiffFeatures*> pointers (const std::vector<RiffFeatures>& v)
{
    std::vector<const RiffFeatures*> out;
    for (const auto& x : v)
        out.push_back (&x);
    return out;
}
}

EvalReport evaluateCorpus (const std::vector<InputSong>& input, const EvalSettings& set, const ProfileSettings& profSet)
{
    EvalReport rep;
    const int every = std::max (2, set.holdOutEvery);

    // Split per band: every n-th counting song goes to the held-back set, offset by the seed.
    std::map<std::pair<std::string, std::string>, std::vector<std::size_t>> byBand;
    for (std::size_t i = 0; i < input.size(); ++i)
        if (input[i].skip.empty())
            byBand[{ input[i].genre, input[i].band }].push_back (i);
    std::set<std::size_t> heldOut;
    for (const auto& [key, idx] : byBand)
    {
        if (idx.size() < 3)
            continue;
        for (std::size_t j = 0; j < idx.size(); ++j)
            if ((j + set.seed) % static_cast<std::size_t> (every) == 0)
                heldOut.insert (idx[j]);
        bool any = false;
        for (const auto i : idx)
            any = any || heldOut.count (i) != 0;
        if (! any)
            heldOut.insert (idx.back());
    }
    std::vector<InputSong> training;
    for (std::size_t i = 0; i < input.size(); ++i)
        if (heldOut.count (i) == 0)
            training.push_back (input[i]);
    const auto prof = buildProfileFrom (training, profSet);
    rep.warnings = prof.warnings;

    for (const auto& genre : prof.genres)
    {
        // Training riffs of every band of the genre, for the scale and the nearest-centre classifier.
        std::vector<std::vector<RiffFeatures>> train (genre.bands.size());
        for (std::size_t b = 0; b < genre.bands.size(); ++b)
            for (const auto& pr : genre.bands[b].riffs)
            {
                std::vector<RiffTextError> errs;
                if (const auto r = parseRiffText (pr.rifftext, errs))
                    train[b].push_back (measureRiff (*r, pr.vector.size() <= 15 || pr.vector[15] == 0, pr.plays, -1));
            }
        std::vector<const RiffFeatures*> genreRiffs;
        std::size_t largest = 0, totalTrain = 0;
        for (const auto& t : train)
        {
            for (const auto& r : t)
                genreRiffs.push_back (&r);
            largest = std::max (largest, t.size());
            totalTrain += t.size();
        }
        const Scale genreScale (genreRiffs);
        std::vector<std::vector<double>> centres (genre.bands.size());
        for (std::size_t b = 0; b < genre.bands.size(); ++b)
        {
            centres[b].assign (featureNames().size(), 0.0);
            for (const auto& r : train[b])
                for (std::size_t k = 0; k < centres[b].size(); ++k)
                    centres[b][k] += r.vector[k] / static_cast<double> (train[b].size());
        }
        auto classify = [&] (const RiffFeatures& f) {
            std::size_t best = 0;
            double bd = 1e300;
            for (std::size_t b = 0; b < centres.size(); ++b)
            {
                if (train[b].empty())
                    continue;
                const double d = genreScale.distance (f.vector, centres[b]);
                if (d < bd)
                {
                    bd = d;
                    best = b;
                }
            }
            return best;
        };

        for (std::size_t bi = 0; bi < genre.bands.size(); ++bi)
        {
            const auto& band = genre.bands[bi];
            BandEval ev;
            ev.genre = genre.genre;
            ev.band = band.band;
            ev.trainSongs = static_cast<int> (band.songs.size());
            ev.trainRiffs = static_cast<int> (train[bi].size());

            std::vector<RiffFeatures> held;
            for (const auto i : heldOut)
                if (input[i].genre == genre.genre && input[i].band == band.band)
                {
                    ++ev.heldOutSongs;
                    for (auto& f : songRiffs (input[i]))
                        held.push_back (std::move (f));
                }
            ev.heldOutRiffs = static_cast<int> (held.size());

            // Generated riffs from the training profile.
            std::vector<RiffFeatures> gen;
            std::set<std::string> texts;
            for (int i = 0; i < set.generated; ++i)
            {
                auto req = set.request;
                req.genre = genre.genre;
                req.band = band.band;
                req.seed = set.seed * 1000003ULL + static_cast<std::uint64_t> (i);
                const auto res = generateFromProfile (prof, req);
                if (! res.ok)
                {
                    ++ev.failedRequests;
                    continue;
                }
                const auto& tr = band.riffs[static_cast<std::size_t> (std::max (0, res.best.templateRiff))];
                gen.push_back (measureRiff (res.best.riff, tr.vector.size() <= 15 || tr.vector[15] == 0, 4, -1));
                ev.longestCopy = std::max (ev.longestCopy, res.best.longestCopy);
                ev.overlap = std::max (ev.overlap, res.best.overlap);
            }
            ev.generatedRiffs = static_cast<int> (gen.size());

            // Without held-back riffs the training riffs are the reference, and there is no yardstick.
            const bool haveHeld = ! held.empty();
            const auto& reference = haveHeld ? held : train[bi];
            const auto names = featureNames();
            double sumOg = 0, sumOt = 0;
            for (std::size_t k = 0; k < names.size(); ++k)
            {
                std::vector<double> r, g, t;
                for (const auto& f : reference)
                    r.push_back (f.vector[k]);
                for (const auto& f : gen)
                    g.push_back (f.vector[k]);
                for (const auto& f : train[bi])
                    t.push_back (f.vector[k]);
                FeatureCompare fc;
                fc.name = names[k];
                std::tie (fc.overlapGenerated, fc.klGenerated) = compareSamples (r, g);
                if (haveHeld)
                    std::tie (fc.overlapTraining, fc.klTraining) = compareSamples (r, t);
                else
                {
                    fc.overlapTraining = -1;
                    fc.klTraining = -1;
                }
                sumOg += fc.overlapGenerated;
                sumOt += fc.overlapTraining;
                ev.features.push_back (fc);
            }
            ev.meanOverlapGenerated = sumOg / static_cast<double> (names.size());
            ev.meanOverlapTraining = haveHeld ? sumOt / static_cast<double> (names.size()) : -1;

            const auto pr = pooled (reference), pg = pooled (gen), pt = pooled (train[bi]);
            double sumJg = 0, sumJt = 0;
            for (const auto& [group, d] : pr)
            {
                GroupCompare gc;
                gc.group = group;
                if (const auto it = pg.find (group); it != pg.end())
                    gc.jsGenerated = jensenShannon (d, it->second);
                else
                    gc.jsGenerated = 1;
                if (! haveHeld)
                    gc.jsTraining = -1;
                else if (const auto it = pt.find (group); it != pt.end())
                    gc.jsTraining = jensenShannon (d, it->second);
                sumJg += gc.jsGenerated;
                sumJt += gc.jsTraining;
                ev.groups.push_back (gc);
            }
            if (! ev.groups.empty())
            {
                ev.meanJsGenerated = sumJg / static_cast<double> (ev.groups.size());
                ev.meanJsTraining = haveHeld ? sumJt / static_cast<double> (ev.groups.size()) : -1;
            }

            // Variety in the band's own scale.
            std::vector<const RiffFeatures*> real = pointers (train[bi]);
            for (const auto& f : held)
                real.push_back (&f);
            const Scale bandScale (pointers (train[bi]));
            ev.diversityReal = meanPairDistance (real, bandScale);
            const auto genP = pointers (gen);
            ev.diversityGenerated = meanPairDistance (genP, bandScale);
            for (std::size_t i = 0; i < genP.size(); ++i)
                for (std::size_t j = i + 1; j < genP.size(); ++j)
                    if (bandScale.distance (genP[i]->vector, genP[j]->vector) < 0.2 * ev.diversityReal + 1e-9)
                        ++ev.nearDuplicatePairs;

            // Attribution among the genre's bands.
            if (genre.bands.size() > 1 && totalTrain > 0)
            {
                ev.chance = static_cast<double> (largest) / static_cast<double> (totalTrain);
                int hits = 0;
                for (const auto& f : gen)
                    hits += classify (f) == bi ? 1 : 0;
                ev.generatedAttributed = gen.empty() ? 0.0 : static_cast<double> (hits) / static_cast<double> (gen.size());
                if (haveHeld)
                {
                    int h = 0;
                    for (const auto& f : held)
                        h += classify (f) == bi ? 1 : 0;
                    ev.heldOutAttributed = static_cast<double> (h) / static_cast<double> (held.size());
                }
            }

            // Verdict in plain words.
            auto& v = ev.verdict;
            if (ev.generatedRiffs == 0)
                v.push_back ("Kein Riff erzeugt: siehe Probleme beim Erzeugen (" + std::to_string (ev.failedRequests) + " Fehlversuche)");
            if (! haveHeld)
                v.push_back ("Zu wenige Songs zum Zurückhalten (unter 3): verglichen wird mit den Trainings-Riffs, ohne Maßstab");
            if (ev.trainSongs + ev.heldOutSongs < 10)
                v.push_back ("Nur " + std::to_string (ev.trainSongs + ev.heldOutSongs) + (ev.trainSongs + ev.heldOutSongs == 1 ? " Song" : " Songs") + ": alle Zahlen unsicher");
            if (haveHeld && ev.generatedRiffs > 0)
            {
                if (ev.meanOverlapGenerated >= ev.meanOverlapTraining - 0.1)
                    v.push_back ("Die Merkmale der erzeugten Riffs streuen ähnlich wie echte Riffs der Band ("
                                 + pct (ev.meanOverlapGenerated) + " Überlappung, echte untereinander " + pct (ev.meanOverlapTraining) + ")");
                else
                {
                    auto sorted = ev.features;
                    std::sort (sorted.begin(), sorted.end(), [] (const FeatureCompare& a, const FeatureCompare& b) {
                        return a.overlapTraining - a.overlapGenerated > b.overlapTraining - b.overlapGenerated;
                    });
                    std::string worst;
                    for (std::size_t i = 0; i < sorted.size() && i < 3; ++i)
                        worst += (i > 0 ? ", " : "") + sorted[i].name;
                    v.push_back ("Erzeugte Riffs weichen ab (" + pct (ev.meanOverlapGenerated) + " Überlappung gegen "
                                 + pct (ev.meanOverlapTraining) + " bei echten), am stärksten: " + worst);
                }
            }
            if (ev.generatedRiffs > 1)
            {
                if (ev.diversityGenerated < 0.5 * ev.diversityReal)
                    v.push_back ("Zu wenig Vielfalt: erzeugte Riffs liegen enger beieinander als die echten");
                if (ev.nearDuplicatePairs > 0)
                    v.push_back (std::to_string (ev.nearDuplicatePairs) + " Paare erzeugter Riffs fast gleich");
            }
            if (ev.generatedAttributed >= 0)
            {
                if (ev.generatedAttributed >= ev.chance + 0.2)
                    v.push_back ("Erzeugte Riffs werden der Band zugeordnet (" + pct (ev.generatedAttributed) + ", Raten "
                                 + pct (ev.chance) + ")");
                else
                    v.push_back ("Erzeugte Riffs sind von den anderen Bands des Genres kaum zu unterscheiden ("
                                 + pct (ev.generatedAttributed) + ", Raten " + pct (ev.chance) + ")");
                if (ev.heldOutAttributed >= 0 && ev.heldOutAttributed < ev.chance + 0.1)
                    v.push_back ("Auch die echten zurückgehaltenen Riffs werden kaum erkannt: die Bands sind in den Tabs schwer zu trennen");
            }
            if (ev.generatedRiffs > 0 && ev.longestCopy >= set.request.maxCopy)
                v.push_back ("Kopierschutz greift an der Grenze (" + std::to_string (ev.longestCopy) + " Anschläge)");
            rep.bands.push_back (std::move (ev));
        }
    }
    return rep;
}
}
