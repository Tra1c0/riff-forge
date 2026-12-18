#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "riffimport/Profile.h"
#include "riffimport/StyleGenerate.h"

namespace riff::style
{
struct EvalSettings
{
    int holdOutEvery = 4;           // every n-th song of a band is held back (offset from the seed); bands under 3 songs keep all
    int generated = 20;             // riffs generated per band from the training profile
    StyleRequest request;           // signature, distance, unlocks, copy limits; genre, band and seed are set per band
    std::uint64_t seed = 1;
};

/** One numeric feature: held-back riffs against generated riffs, and against the training riffs as the yardstick
    of what "same style" looks like in this corpus (MGEval: overlapping area and symmetrised KL of the densities). */
struct FeatureCompare
{
    std::string name;
    double overlapGenerated = 0;    // 0..1, 1 = same distribution
    double overlapTraining = 0;
    double klGenerated = 0;         // symmetrised, nats
    double klTraining = 0;
};

/** One categorical group: Jensen-Shannon divergence (bits) of the pooled distributions. */
struct GroupCompare
{
    std::string group;
    double jsGenerated = 0;
    double jsTraining = 0;
};

struct BandEval
{
    std::string genre;
    std::string band;
    int trainSongs = 0;
    int heldOutSongs = 0;
    int trainRiffs = 0;
    int heldOutRiffs = 0;
    int generatedRiffs = 0;
    int failedRequests = 0;
    std::vector<FeatureCompare> features;
    std::vector<GroupCompare> groups;
    double meanOverlapGenerated = 0, meanOverlapTraining = 0;
    double meanJsGenerated = 0, meanJsTraining = 0;
    double diversityGenerated = 0;  // mean pairwise distance of the generated riffs (training standard deviations)
    double diversityReal = 0;       // same for the band's real riffs
    int nearDuplicatePairs = 0;     // generated pairs closer than a fifth of the real riffs' mean distance
    /** Share of riffs a nearest-centre classifier over the genre's bands (training riffs) puts into this band;
        -1 with a single band in the genre. */
    double generatedAttributed = -1;
    double heldOutAttributed = -1;
    double chance = -1;             // the classifier's share by guessing the largest band
    int longestCopy = 0;            // over all generated riffs
    double overlap = 0;
    std::vector<std::string> verdict;   // German, plain lines
};

struct EvalReport
{
    std::vector<BandEval> bands;
    std::vector<std::string> warnings;
};

/** Holds back songs per band, builds a profile from the rest, generates riffs from it and compares them with the
    held-back riffs. Deterministic for equal input and settings. Uses no song twice across the split. */
EvalReport evaluateCorpus (const std::vector<InputSong>&, const EvalSettings& = {}, const ProfileSettings& = {});
}
