#include "riffcore/Scales.h"

#include <algorithm>

namespace riff
{
namespace
{
// All tables DEF (interval definitions of the scales and chord shapes).
const std::vector<Scale>& scales()
{
    static const std::vector<Scale> s {
        { "ionian", "Ionisch", { 0, 2, 4, 5, 7, 9, 11 } },
        { "dorian", "Dorisch", { 0, 2, 3, 5, 7, 9, 10 } },
        { "phrygian", "Phrygisch", { 0, 1, 3, 5, 7, 8, 10 } },
        { "lydian", "Lydisch", { 0, 2, 4, 6, 7, 9, 11 } },
        { "mixolydian", "Mixolydisch", { 0, 2, 4, 5, 7, 9, 10 } },
        { "aeolian", "Äolisch", { 0, 2, 3, 5, 7, 8, 10 } },
        { "locrian", "Lokrisch", { 0, 1, 3, 5, 6, 8, 10 } },
        { "harmonic-minor", "Harmonisch Moll", { 0, 2, 3, 5, 7, 8, 11 } },
        { "phrygian-dominant", "Phrygisch-Dominant", { 0, 1, 4, 5, 7, 8, 10 } },
        { "minor-pentatonic", "Moll-Pentatonik", { 0, 3, 5, 7, 10 } },
        { "blues", "Blues", { 0, 3, 5, 6, 7, 10 } },
        { "diminished-hw", "Vermindert Halbton-Ganzton", { 0, 1, 3, 4, 6, 7, 9, 10 } },
        { "diminished-wh", "Vermindert Ganzton-Halbton", { 0, 2, 3, 5, 6, 8, 9, 11 } },
        { "whole-tone", "Ganzton", { 0, 2, 4, 6, 8, 10 } },
        { "chromatic", "Chromatisch", { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11 } },
    };
    return s;
}

const std::vector<ChordShape>& chords()
{
    static const std::vector<ChordShape> c {
        { "single", "Einzelton", { 0 } },
        { "power5", "Powerchord (Quinte)", { 0, 7 } },
        { "power58", "Powerchord mit Oktave", { 0, 7, 12 } },
        { "power4", "Quart-Powerchord", { 0, 5 } },
        { "octave", "Oktave", { 0, 12 } },
        { "tritone", "Tritonus", { 0, 6 } },
    };
    return c;
}
}

std::span<const Scale> allScales() { return scales(); }
std::span<const ChordShape> allChords() { return chords(); }

const Scale* findScale (std::string_view id)
{
    for (const auto& s : scales())
        if (s.id == id)
            return &s;
    return nullptr;
}

const ChordShape* findChord (std::string_view id)
{
    for (const auto& c : chords())
        if (c.id == id)
            return &c;
    return nullptr;
}

int resolveRoot (const Params& p)
{
    if (p.pitch.rootMidi >= 0)
        return p.pitch.rootMidi;
    const auto& open = p.global.instrument.openMidi;
    return open.empty() ? 40 : open.front();        // DEF: low E of standard tuning as last resort
}

bool inScale (const Scale& s, int degree)
{
    const int pc = ((degree % 12) + 12) % 12;
    return std::find (s.pcs.begin(), s.pcs.end(), pc) != s.pcs.end();
}
}
