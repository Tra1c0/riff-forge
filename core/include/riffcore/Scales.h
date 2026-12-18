#pragma once

#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "riffcore/Params.h"

namespace riff
{
/** Pitch classes in semitones above the root (DEF). */
struct Scale
{
    std::string id;
    std::string nameDe;
    std::vector<int> pcs;
};

/** Intervals in semitones above the lowest note (DEF). */
struct ChordShape
{
    std::string id;
    std::string nameDe;
    std::vector<int> intervals;
};

std::span<const Scale> allScales();
const Scale* findScale (std::string_view id);
std::span<const ChordShape> allChords();
const ChordShape* findChord (std::string_view id);
/** pitch.rootMidi, or the lowest open string when -1. */
int resolveRoot (const Params&);
/** Works for negative degrees (degree is taken modulo 12). */
bool inScale (const Scale&, int degree);
}
