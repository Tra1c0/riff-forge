#pragma once

#include <string>
#include <vector>

#include "riffcore/Model.h"
#include "riffimport/Songsterr.h"

namespace riff::import
{
/** What a stretch of a song is, as far as the extraction can tell. Only Riff counts in a band profile;
    everything else goes to the review view, where the author can change it. */
enum class PartKind
{
    Riff,       // repeated rhythm-guitar figure
    Lead,       // repeated, but single notes high up: melody or harmony guitar
    Solo,       // legato, taps and bends high up, or a section called solo
    Fill,       // short, played once (at most one bar)
    Unclear     // played once and longer: transition, through-composed part or misread
};

std::string partKindName (PartKind);

/** One place in the song where a unit is played (repeats in a row included). */
struct Occurrence
{
    Tick onset = 0;             // song ticks
    int firstBar = 1;           // 1-based
    int repeats = 1;            // the unit played this many times in a row from here
    int transpose = 0;          // semitones against the family's first occurrence
};

/** A unit of the song: one cycle of a repeated figure, or a stretch played once. */
struct Part
{
    PartKind kind = PartKind::Unclear;
    int family = -1;            // parts of one riff family share the number; -1 for parts played once
    std::string section;        // tab section the first occurrence lies in ("" if none)
    Tick onset = 0;             // first occurrence, song ticks
    Tick length = 0;            // one cycle
    int firstBar = 1;           // 1-based
    int barCount = 1;           // bars the first cycle touches
    bool barAligned = true;     // false: the cycle runs against the bar lines (polymeter)
    Tick frame = 0;             // for a cycle against the bars: the stretch it runs over before it is cut
    std::vector<Occurrence> occurrences;
    std::vector<std::string> reasons;   // why the kind was chosen, German, for the review view
    /** The cycle itself, starting at tick 0, bars re-cut from the song's bar at its start. */
    Riff riff;
};

struct Extraction
{
    std::vector<Part> parts;    // in song order of their first occurrence
    /** One part per family plus the stretches played once; each family counts once in a profile. */
    int families = 0;
};

/** Splits a song into riff cycles and the rest. Section starts are hard boundaries and give names.
    Repeats are found on the notes themselves, so a cycle need not match the bar lines; families are
    found across the song independent of transposition and of where in the cycle a repeat starts. */
Extraction extractParts (const Riff& song, const std::vector<Section>& sections);
}
