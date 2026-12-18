#include "riffimport/Cluster.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace riff::style
{
namespace
{
// splitmix64: self-contained so results match across standard libraries.
struct SplitMix64
{
    std::uint64_t state;

    std::uint64_t next()
    {
        std::uint64_t z = (state += 0x9E3779B97F4A7C15ULL);
        z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
        z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
        return z ^ (z >> 31);
    }
};

double cleanDistance (double d)
{
    return std::isfinite (d) ? d : 0.0;
}

// Total cost of a medoid set: sum over items of the distance to the nearest medoid.
double totalCost (const DistanceMatrix& d, const std::vector<int>& medoids)
{
    double sum = 0;
    for (std::size_t j = 0; j < d.size(); ++j)
    {
        double best = std::numeric_limits<double>::max();
        for (int m : medoids)
            best = std::min (best, cleanDistance (d[j][(std::size_t) m]));
        sum += best;
    }
    return sum;
}

std::vector<int> buildMedoids (const DistanceMatrix& d, int k)
{
    const auto n = d.size();
    std::vector<int> medoids;
    std::vector<bool> isMedoid (n, false);
    std::vector<double> nearest (n, std::numeric_limits<double>::max());

    for (int step = 0; step < k; ++step)
    {
        int bestItem = -1;
        double bestScore = 0;
        for (std::size_t c = 0; c < n; ++c)
        {
            if (isMedoid[c])
                continue;
            double score = 0;
            if (step == 0)
            {
                // First medoid: smallest total distance (score is negated sum).
                double sum = 0;
                for (std::size_t j = 0; j < n; ++j)
                    sum += cleanDistance (d[c][j]);
                score = -sum;
            }
            else
            {
                // Later medoids: largest total reduction of the nearest distances.
                for (std::size_t j = 0; j < n; ++j)
                    score += std::max (0.0, nearest[j] - cleanDistance (d[c][j]));
            }
            if (bestItem < 0 || score > bestScore)
            {
                bestItem = (int) c;
                bestScore = score;
            }
        }
        medoids.push_back (bestItem);
        isMedoid[(std::size_t) bestItem] = true;
        for (std::size_t j = 0; j < n; ++j)
            nearest[j] = std::min (nearest[j], cleanDistance (d[(std::size_t) bestItem][j]));
    }
    return medoids;
}
}

Clustering kMedoids (const DistanceMatrix& d, int k)
{
    Clustering result;
    const int n = (int) d.size();
    if (n == 0 || k < 1)
        return result;
    k = std::min (k, n);

    auto medoids = buildMedoids (d, k);

    // SWAP: apply the best improving exchange until none is left.
    double cost = totalCost (d, medoids);
    for (int iter = 0; iter < 100 + n; ++iter)
    {
        double bestCost = cost;
        int bestSlot = -1, bestItem = -1;
        for (int slot = 0; slot < k; ++slot)
        {
            for (int h = 0; h < n; ++h)
            {
                if (std::find (medoids.begin(), medoids.end(), h) != medoids.end())
                    continue;
                auto trial = medoids;
                trial[(std::size_t) slot] = h;
                const double c = totalCost (d, trial);
                if (c < bestCost - 1e-12 * std::max (1.0, std::abs (cost)))
                {
                    bestCost = c;
                    bestSlot = slot;
                    bestItem = h;
                }
            }
        }
        if (bestSlot < 0)
            break;
        medoids[(std::size_t) bestSlot] = bestItem;
        cost = bestCost;
    }

    std::sort (medoids.begin(), medoids.end());
    result.k = k;
    result.medoids = medoids;
    result.assignment.assign ((std::size_t) n, 0);
    for (int j = 0; j < n; ++j)
    {
        int bestGroup = 0;
        double best = std::numeric_limits<double>::max();
        for (int g = 0; g < k; ++g)
        {
            // A medoid always belongs to its own group, even with zero-distance duplicates.
            if (medoids[(std::size_t) g] == j)
            {
                bestGroup = g;
                break;
            }
            const double dist = cleanDistance (d[(std::size_t) j][(std::size_t) medoids[(std::size_t) g]]);
            if (dist < best)
            {
                best = dist;
                bestGroup = g;
            }
        }
        result.assignment[(std::size_t) j] = bestGroup;
    }
    result.silhouette = silhouette (d, result.assignment);
    return result;
}

double silhouette (const DistanceMatrix& d, const std::vector<int>& assignment)
{
    const auto n = std::min (d.size(), assignment.size());
    if (n == 0)
        return 0;

    int groups = 0;
    for (std::size_t i = 0; i < n; ++i)
        groups = std::max (groups, assignment[i] + 1);
    if (groups < 2)
        return 0;

    std::vector<int> size ((std::size_t) groups, 0);
    for (std::size_t i = 0; i < n; ++i)
        if (assignment[i] >= 0)
            ++size[(std::size_t) assignment[i]];

    double total = 0;
    std::vector<double> sum ((std::size_t) groups);
    for (std::size_t i = 0; i < n; ++i)
    {
        const int own = assignment[i];
        if (own < 0 || size[(std::size_t) own] < 2)
            continue; // singleton: silhouette 0

        std::fill (sum.begin(), sum.end(), 0.0);
        for (std::size_t j = 0; j < n; ++j)
            if (j != i && assignment[j] >= 0)
                sum[(std::size_t) assignment[j]] += cleanDistance (d[i][j]);

        const double a = sum[(std::size_t) own] / (size[(std::size_t) own] - 1);
        double b = std::numeric_limits<double>::max();
        for (int g = 0; g < groups; ++g)
            if (g != own && size[(std::size_t) g] > 0)
                b = std::min (b, sum[(std::size_t) g] / size[(std::size_t) g]);
        if (b == std::numeric_limits<double>::max())
            continue;

        const double m = std::max (a, b);
        if (m > 0)
            total += (b - a) / m;
    }
    return total / (double) n;
}

double stability (const DistanceMatrix& d, const Clustering& c, int rounds, std::uint64_t seed)
{
    const int n = (int) d.size();
    if (c.k <= 1)
        return 1.0;
    if (n == 0 || rounds < 1 || (int) c.assignment.size() != n)
        return 0.0;

    SplitMix64 rng { seed };
    double roundSum = 0;
    int validRounds = 0;

    for (int r = 0; r < rounds; ++r)
    {
        std::vector<bool> drawn ((std::size_t) n, false);
        for (int i = 0; i < n; ++i)
            drawn[(std::size_t) (rng.next() % (std::uint64_t) n)] = true;

        std::vector<int> items; // distinct sampled items, ascending
        for (int i = 0; i < n; ++i)
            if (drawn[(std::size_t) i])
                items.push_back (i);
        if ((int) items.size() <= c.k)
            continue;

        DistanceMatrix sub (items.size(), std::vector<double> (items.size()));
        for (std::size_t a = 0; a < items.size(); ++a)
            for (std::size_t b = 0; b < items.size(); ++b)
                sub[a][b] = d[(std::size_t) items[a]][(std::size_t) items[b]];
        const auto sample = kMedoids (sub, c.k);

        double groupSum = 0;
        int groupCount = 0;
        for (int g = 0; g < c.k; ++g)
        {
            std::vector<int> orig;
            for (std::size_t a = 0; a < items.size(); ++a)
                if (c.assignment[(std::size_t) items[a]] == g)
                    orig.push_back ((int) a);
            if (orig.empty())
                continue;

            double best = 0;
            for (int h = 0; h < sample.k; ++h)
            {
                int inter = 0, other = 0;
                std::size_t p = 0;
                for (std::size_t a = 0; a < items.size(); ++a)
                {
                    const bool inSample = sample.assignment[a] == h;
                    const bool inOrig = p < orig.size() && orig[p] == (int) a;
                    if (inOrig)
                        ++p;
                    inter += (inSample && inOrig) ? 1 : 0;
                    other += (inSample || inOrig) ? 1 : 0;
                }
                if (other > 0)
                    best = std::max (best, (double) inter / other);
            }
            groupSum += best;
            ++groupCount;
        }
        if (groupCount > 0)
        {
            roundSum += groupSum / groupCount;
            ++validRounds;
        }
    }
    return validRounds > 0 ? roundSum / validRounds : 0.0;
}

Clustering chooseClusters (const DistanceMatrix& d, int maxK, int rounds, std::uint64_t seed, double minSilhouette)
{
    const int n = (int) d.size();
    if (n == 0)
        return {};

    Clustering best = kMedoids (d, 1);
    if (n >= 3)
    {
        Clustering bestMulti;
        for (int k = 2; k <= std::min (maxK, n - 1); ++k)
        {
            auto cand = kMedoids (d, k);
            if (bestMulti.k == 0 || cand.silhouette > bestMulti.silhouette)
                bestMulti = std::move (cand);
        }
        if (bestMulti.k > 1 && bestMulti.silhouette >= minSilhouette)
            best = std::move (bestMulti);
    }
    best.stability = stability (d, best, rounds, seed);
    return best;
}
}
