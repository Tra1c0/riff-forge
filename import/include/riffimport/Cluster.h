#pragma once

#include <cstdint>
#include <vector>

namespace riff::style
{
/** Square, symmetric matrix of distances, zero on the diagonal. */
using DistanceMatrix = std::vector<std::vector<double>>;

struct Clustering
{
    int k = 0;
    std::vector<int> medoids;       // item indices, one per group, sorted ascending
    std::vector<int> assignment;    // per item: group index 0..k-1 (index into medoids)
    double silhouette = 0;          // mean silhouette; 0 for k == 1
    double stability = 0;           // mean bootstrap Jaccard of the groups; 1 for k == 1
};

/** k-medoids (PAM: BUILD then SWAP) on a distance matrix. Deterministic: ties go to the lower index. */
Clustering kMedoids (const DistanceMatrix&, int k);

/** Mean silhouette of an assignment (Rousseeuw 1987); items alone in their group count 0. */
double silhouette (const DistanceMatrix&, const std::vector<int>& assignment);

/** Bootstrap stability of a grouping (Hennig 2007): resample items with replacement, cluster the sample with the
    same k, and average per group the best Jaccard match; result is the mean over groups. Seeded, deterministic. */
double stability (const DistanceMatrix&, const Clustering&, int rounds, std::uint64_t seed);

/** Chooses k in 1..maxK by silhouette (k > 1 must reach silhouette >= minSilhouette, else k = 1), then fills
    stability. maxK is clipped to n - 1. Empty matrix: k = 0. */
Clustering chooseClusters (const DistanceMatrix&, int maxK, int rounds, std::uint64_t seed, double minSilhouette = 0.25);
}
