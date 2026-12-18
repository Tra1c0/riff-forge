#pragma once

#include <cstdint>
#include <vector>

#include "riffcore/Model.h"
#include "riffcore/Params.h"

namespace riff
{
/** All values PRAXIS. */
struct PerfParams
{
    int velAccent = 118;
    int velNormal = 100;
    int velPalmMute = 84;
    int velDead = 60;
    int staccatoPermille = 500;
};

/** One sounding note. on/off in ticks from the start of the first repeat. */
struct PerfNote
{
    Tick on = 0;
    Tick off = 0;
    int midi = 0;
    std::uint8_t velocity = 100;
    int string = 0;
    std::uint16_t artic = 0;
    int eventIndex = 0;             // index into Riff::events
};

struct PerfDrum
{
    Tick on = 0;
    DrumVoice voice = DrumVoice::Kick;
    std::uint8_t velocity = 100;
};

/** Time list for playback and MIDI export. Notes sorted by (on, string), drums by on. */
struct Performance
{
    std::vector<PerfNote> notes;
    std::vector<PerfDrum> drums;
    Tick riffLength = 0;
    int repeats = 1;
    int bpm = 120;
    std::vector<Bar> bars;          // bars of all repeats
    Tick totalLength() const { return riffLength * repeats; }
};

/** Swing and humanisation come from params.rhythm and exist only in this list, never in the model. */
Performance buildPerformance (const Riff&, const Params&, int repeats, std::uint64_t humanizeSeed, const PerfParams& = {});
/** General MIDI drum note (DEF): Kick 36, Snare 38, HatClosed 42, Crash 49. */
int gmDrumNote (DrumVoice);
}
