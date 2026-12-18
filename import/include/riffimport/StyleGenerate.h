#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "riffcore/Model.h"
#include "riffimport/Profile.h"

namespace riff::style
{
struct StyleRequest
{
    std::string genre;
    std::string band;
    int type = -1;                  // riff type of the band (index into BandProfile::types); -1 = any
    /** 0 genre-typical, 1 the band as measured, above 1 exaggerated (up to 2). */
    double signature = 1.0;
    /** 0 the usual of the riff type, up to 1 deliberately further out (flatter choices, frame from the band). */
    double distance = 0.0;
    /** Vocabulary the author unlocks beyond the corpus: "technik:t", "dauer:16T", "taktart:7/8", "tonklasse:6". */
    std::vector<std::string> unlock;
    int maxCopy = 5;                // no more than this many strokes in a row (duration and step) from any corpus riff
    double maxOverlap = 0.6;        // share of 4-stroke figures shared with one corpus riff, above = near copy
    int candidates = 32;            // complete riffs drawn per request; the best valid one wins
    std::uint64_t seed = 1;
};

struct StyleRiff
{
    Riff riff;                      // one cycle, solved on the fretboard; drums empty
    std::vector<std::string> explanation;   // German, one line per decision, with sources from the profile
    int templateRiff = -1;          // index into BandProfile::riffs whose frame (meter, length, tempo, tuning) was used
    int type = -1;
    double logProb = 0;             // per stroke under the band model
    int longestCopy = 0;            // longest run of strokes shared with a corpus riff
    double overlap = 0;             // highest share of 4-stroke figures shared with one corpus riff
};

struct StyleResult
{
    bool ok = false;
    StyleRiff best;
    std::vector<StyleRiff> others;  // further valid candidates, best first (at most 4)
    /** German; why nothing came out, or what was relaxed on purpose (never silently). */
    std::vector<std::string> problems;
};

/** Draws new riffs in the style of a band from its profile: closed vocabulary (only what the riff type or band
    plays, plus unlocks), backed-off low-order transitions mixed between genre and band by the signature strength,
    search with backtracking under the hard rules (cycle length, register, playability), and a copy guard against
    every corpus riff. Deterministic for equal profile, request and version. */
StyleResult generateFromProfile (const StyleProfile&, const StyleRequest&);
}
