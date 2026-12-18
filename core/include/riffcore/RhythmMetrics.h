#pragma once

#include <span>
#include <vector>

#include "riffcore/Pattern.h"
#include "riffcore/Time.h"

namespace riff
{
/** The pattern spans exactly the bars; it is read as a loop. */
struct MetricContext
{
    std::span<const Bar> bars;
    std::span<const int> grouping;
    Tick grid = kSixteenth;
};

/** Longuet-Higgins & Lee syncopation as in Fitch & Rosenfeld 2007, appendix (S-LHL). */
int    lhlSyncopation (const PatternSpan&, const MetricContext&);
/** Contribution of each onset to lhlSyncopation (same order as the onsets). */
std::vector<int> lhlPerOnset (const PatternSpan&, const MetricContext&);
/** lhlSyncopation / bar count. */
double lhlPerBar (const PatternSpan&, const MetricContext&);
/** Weighted note-to-beat distance (S-WNBD2005). */
double wnbd (const PatternSpan&, const MetricContext&);
/** Shannon entropy (bits) of the inter-onset intervals, looped. */
double ioiEntropy (const PatternSpan&);
/** 1 - mean Hamming distance ratio of adjacent bars of equal length (S-MUSPY); 1 without such a pair. */
double grooveConsistency (const PatternSpan&, const MetricContext&);
}
