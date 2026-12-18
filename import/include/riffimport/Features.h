#pragma once

#include <string>
#include <vector>

#include "riffcore/Model.h"
#include "riffimport/Profile.h"

namespace riff::style
{
/** What one riff cycle looks like, measured for a style profile. Every group is a distribution that sums to 1
    over this riff (per stroke, per note or once per riff, see Features.cpp), so that riffs of different length
    weigh the same. Pitches are measured against the lowest open string and the estimated tonic, durations
    against the quarter, so that tunings and tempi stay comparable; the tuning itself is a group of its own. */
struct RiffFeatures
{
    Groups groups;
    std::vector<std::string> unknown;   // groups the tab does not tell (no stroke directions notated, ...)
    std::vector<double> vector;         // numeric features in the order of featureNames()
    /** One token per stroke for gestures: duration to the next stroke, step of the lowest note, chord, technique.
        The cycle wraps: the token of the first stroke knows the last one. */
    std::vector<std::string> tokens;
    int tonic = 0;                      // estimated tonic, pitch class 0..11
};

/** Names of RiffFeatures::vector, German, short. */
const std::vector<std::string>& featureNames();

/** German display name of a group ("dauer" -> "Notenwerte"). Unknown groups are returned as they are. */
std::string groupName (const std::string& group);

/** German reading of an outcome of a group ("dauer", "8T" -> "Achteltriole"). */
std::string keyName (const std::string& group, const std::string& key);

/** German reading of a gesture key (tokens joined by ' '). */
std::string gestureText (const std::string& key);

/** Measures one cycle. barAligned false marks a cycle running against the bar lines; plays is how often the family
    is played in the song. song is written into the distribution sources. */
RiffFeatures measureRiff (const Riff& cycle, bool barAligned, int plays, int song);

/** Ticks of a duration key of the group "dauer" ("8", "16T", "5x16"); 0 for "lang", "andere" or unknown keys. */
Tick durationTicks (const std::string& key);

/** Tuning as a short key: string count, drop or standard-like, lowest note ("7 Saiten, Standard, B1"). */
std::string tuningKey (const Instrument&);
}
