#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include "riffimport/Cluster.h"

#include <cmath>
#include <cstdint>

using namespace riff::style;
using Catch::Matchers::WithinAbs;

namespace
{
// 1D points to an absolute-difference distance matrix.
DistanceMatrix fromPoints (const std::vector<double>& p)
{
    DistanceMatrix d (p.size(), std::vector<double> (p.size()));
    for (std::size_t i = 0; i < p.size(); ++i)
        for (std::size_t j = 0; j < p.size(); ++j)
            d[i][j] = std::abs (p[i] - p[j]);
    return d;
}

// Blobs of `per` points each, centres 100 apart, small deterministic jitter.
std::vector<double> blobs (int count, int per)
{
    std::vector<double> p;
    for (int b = 0; b < count; ++b)
        for (int i = 0; i < per; ++i)
            p.push_back (b * 100.0 + ((i * 7) % 5) * 0.5);
    return p;
}

std::vector<double> noise (int n)
{
    std::uint64_t s = 12345;
    std::vector<double> p;
    for (int i = 0; i < n; ++i)
    {
        s = s * 6364136223846793005ULL + 1442695040888963407ULL;
        p.push_back ((double) (s >> 40) / (double) (1 << 24));
    }
    return p;
}
}

TEST_CASE ("cluster: two blobs found", "[cluster]")
{
    const auto c = chooseClusters (fromPoints (blobs (2, 10)), 5, 30, 1);
    REQUIRE (c.k == 2);
    REQUIRE (c.assignment.size() == 20);
    for (int i = 0; i < 20; ++i)
        REQUIRE (c.assignment[(std::size_t) i] == (i < 10 ? 0 : 1));
    REQUIRE (c.medoids[0] < 10);
    REQUIRE (c.medoids[1] >= 10);
    REQUIRE (c.silhouette > 0.9);
}

TEST_CASE ("cluster: three blobs found", "[cluster]")
{
    const auto c = chooseClusters (fromPoints (blobs (3, 8)), 6, 30, 1);
    REQUIRE (c.k == 3);
    for (int i = 0; i < 24; ++i)
        REQUIRE (c.assignment[(std::size_t) i] == i / 8);
}

TEST_CASE ("cluster: one blob gives k=1", "[cluster]")
{
    // Equidistant items: no structure, every split has silhouette 0.
    DistanceMatrix d (12, std::vector<double> (12, 1.0));
    for (std::size_t i = 0; i < 12; ++i)
        d[i][i] = 0.0;
    const auto c = chooseClusters (d, 5, 20, 1);
    REQUIRE (c.k == 1);
    REQUIRE (c.medoids.size() == 1);
    REQUIRE (c.silhouette == 0.0);
    REQUIRE (c.stability == 1.0);
}

TEST_CASE ("cluster: degenerate inputs", "[cluster]")
{
    const auto empty = chooseClusters ({}, 5, 10, 1);
    REQUIRE (empty.k == 0);
    REQUIRE (empty.assignment.empty());

    const auto one = chooseClusters (DistanceMatrix { { 0.0 } }, 5, 10, 1);
    REQUIRE (one.k == 1);
    REQUIRE (one.medoids == std::vector<int> { 0 });
    REQUIRE (one.assignment == std::vector<int> { 0 });

    // All-identical items: no NaN, k = 1.
    const auto same = chooseClusters (DistanceMatrix (6, std::vector<double> (6, 0.0)), 4, 10, 1);
    REQUIRE (same.k == 1);
    REQUIRE_FALSE (std::isnan (same.silhouette));
    REQUIRE_FALSE (std::isnan (same.stability));

    // kMedoids with duplicates keeps medoids distinct and sorted.
    const auto dup = kMedoids (DistanceMatrix (4, std::vector<double> (4, 0.0)), 3);
    REQUIRE (dup.medoids == std::vector<int> { 0, 1, 2 });
}

TEST_CASE ("cluster: deterministic", "[cluster]")
{
    const auto d = fromPoints (noise (30));
    const auto a = chooseClusters (d, 5, 25, 99);
    const auto b = chooseClusters (d, 5, 25, 99);
    REQUIRE (a.k == b.k);
    REQUIRE (a.medoids == b.medoids);
    REQUIRE (a.assignment == b.assignment);
    REQUIRE (a.silhouette == b.silhouette);
    REQUIRE (a.stability == b.stability);
}

TEST_CASE ("cluster: stability high for blobs, lower for noise", "[cluster]")
{
    const auto dBlobs = fromPoints (blobs (3, 10));
    const auto blobsC = kMedoids (dBlobs, 3);
    const double sBlobs = stability (dBlobs, blobsC, 50, 7);
    REQUIRE (sBlobs > 0.9);

    const auto dNoise = fromPoints (noise (30));
    const auto noiseC = kMedoids (dNoise, 3);
    const double sNoise = stability (dNoise, noiseC, 50, 7);
    REQUIRE (sNoise < sBlobs);
    REQUIRE (sNoise < 0.9);
}

TEST_CASE ("cluster: silhouette hand-computed", "[cluster]")
{
    // Points 0, 1, 10 with groups {0,1} and {2}.
    // item0: a=1, b=10 -> 0.9; item1: a=1, b=9 -> 8/9; item2: singleton -> 0.
    const auto d = fromPoints ({ 0.0, 1.0, 10.0 });
    const double expected = (0.9 + 8.0 / 9.0 + 0.0) / 3.0;
    REQUIRE_THAT (silhouette (d, { 0, 0, 1 }), WithinAbs (expected, 1e-12));
    REQUIRE (silhouette (d, { 0, 0, 0 }) == 0.0);
}
