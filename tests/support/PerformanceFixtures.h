#pragma once

#include <riffcore/Performance.h>

namespace perftest
{
// One bar of the given signature with one note per beat on string 0, each
// filling its beat, so note off and next note on share a tick.
inline riff::Performance oneBar (riff::TimeSig sig = { 4, 4 }, int bpm = 120)
{
    riff::Performance p;
    p.bpm = bpm;
    p.riffLength = sig.barTicks();
    p.bars = { { sig, 0 } };
    for (int b = 0; b < sig.num; ++b)
        p.notes.push_back ({ b * sig.beatTicks(), (b + 1) * sig.beatTicks(), 40 + b, 100, 0, 0, b });
    return p;
}

// Bar with two strings, palm mutes and drums, for tests that listen to the output.
inline riff::Performance band()
{
    auto p = oneBar();
    for (auto& n : p.notes)
        n.artic = n.eventIndex % 2 == 0 ? riff::PalmMute : riff::ArticNone;
    const auto low = p.notes;
    p.notes.clear();
    for (auto n : low)
    {
        p.notes.push_back (n);
        n.string = 1;
        n.midi += 7;
        p.notes.push_back (n);
    }
    p.drums = { { 0, riff::DrumVoice::Kick, 110 }, { 0, riff::DrumVoice::Crash, 110 },
                { riff::kQuarter, riff::DrumVoice::Snare, 110 }, { 2 * riff::kQuarter, riff::DrumVoice::Kick, 110 },
                { 2 * riff::kQuarter + riff::kEighth, riff::DrumVoice::HatClosed, 80 },
                { 3 * riff::kQuarter, riff::DrumVoice::Snare, 110 } };
    return p;
}
} // namespace perftest
