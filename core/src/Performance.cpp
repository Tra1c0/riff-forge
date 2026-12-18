#include "riffcore/Performance.h"

#include <algorithm>
#include <map>
#include <numeric>

#include "riffcore/Rng.h"

namespace riff
{
namespace
{
std::uint8_t clampVel (int v) { return static_cast<std::uint8_t> (std::clamp (v, 1, 127)); }

int velocityFor (std::uint16_t artic, const PerfParams& p)
{
    if ((artic & Dead) != 0)
        return p.velDead;
    if ((artic & Accent) != 0)
        return p.velAccent;
    if ((artic & PalmMute) != 0)
        return p.velPalmMute;
    return p.velNormal;
}

/** Swing (PRAXIS): positions at an odd multiple of swingUnit inside the bar move back by unit * permille / 3000. */
struct Swing
{
    const std::vector<Bar>& bars;
    Tick unit;
    int permille;

    Tick apply (Tick t) const
    {
        if (permille <= 0 || unit <= 0 || bars.empty())
            return t;
        auto it = std::upper_bound (bars.begin(), bars.end(), t, [] (Tick v, const Bar& b) { return v < b.start; });
        const Bar& bar = it == bars.begin() ? bars.front() : *(it - 1);
        const Tick pos = t - bar.start;
        return pos % (2 * unit) == unit ? t + unit * permille / 3000 : t;
    }
};
}

int gmDrumNote (DrumVoice v)
{
    switch (v)
    {
        case DrumVoice::Kick: return 36;
        case DrumVoice::Snare: return 38;
        case DrumVoice::HatClosed: return 42;
        case DrumVoice::Crash: return 49;
    }
    return 36;
}

int soundingMidi (const Note& n, std::uint16_t artic, const Instrument& inst)
{
    if ((artic & Harmonic) == 0 || n.midi < 0 || (n.fret == 0 && (artic & Tap) == 0))
        return n.midi;
    if ((artic & Tap) == 0 && n.string >= 0 && n.string < inst.strings() && n.fret > 0)
    {
        const int open = inst.openMidi[static_cast<std::size_t> (n.string)];
        switch (n.fret)
        {
            case 12: return open + 12;
            case 7: case 19: return open + 19;
            case 5: case 24: return open + 24;
            case 4: case 9: case 16: return open + 28;
            default: break;
        }
    }
    return std::min (n.midi + 12, 127);
}

bool prefersCleanTone (const Performance& p)
{
    if (p.notes.empty())
        return false;
    std::size_t ringing = 0, muted = 0;
    for (const auto& n : p.notes)
    {
        ringing += (n.artic & (LetRing | Harmonic | Tap)) != 0 ? 1 : 0;
        muted += (n.artic & (PalmMute | Dead)) != 0 ? 1 : 0;
    }
    return ringing * 4 >= p.notes.size() && muted * 4 < p.notes.size();
}

Performance buildPerformance (const Riff& riff, const Params& params, int repeats, std::uint64_t humanizeSeed,
                              const PerfParams& pp)
{
    Performance out;
    out.repeats = std::max (1, repeats);
    out.riffLength = riff.length();
    out.bpm = riff.bpm;
    for (int k = 0; k < out.repeats; ++k)
        for (const auto& b : riff.bars)
            out.bars.push_back ({ b.sig, b.start + k * out.riffLength });

    const Swing swing { out.bars, params.rhythm.swingUnit, params.rhythm.swingPermille };
    const bool humanize = params.rhythm.humanizeTicks > 0 || params.rhythm.humanizeVelocity > 0;
    Rng rng = substream (humanizeSeed, Stage::Humanize);
    const int strings = riff.instrument.strings();

    std::vector<int> order (riff.events.size());
    std::iota (order.begin(), order.end(), 0);
    std::stable_sort (order.begin(), order.end(), [&] (int a, int b) { return riff.events[static_cast<std::size_t> (a)].onset
                                                                           < riff.events[static_cast<std::size_t> (b)].onset; });

    Tick prevOn = 0;
    for (int k = 0; k < out.repeats; ++k)
        for (const int idx : order)
        {
            const auto& e = riff.events[static_cast<std::size_t> (idx)];
            const Tick shift = k * out.riffLength;
            Tick on = e.onset + shift;
            Tick off = (e.artic & Staccato) != 0 ? on + e.duration * pp.staccatoPermille / 1000 : on + e.duration;
            if ((e.artic & LetRing) != 0 && (e.artic & Staccato) == 0)
                off = std::max (off, shift + out.riffLength);      // rings on; cut below at the next note on its string
            off = std::max (off, on + 1);
            on = swing.apply (on);
            off = std::max (swing.apply (off), on + 1);

            int dv = 0;
            if (humanize)
            {
                const Tick dt = rng.range (-params.rhythm.humanizeTicks, params.rhythm.humanizeTicks);
                dv = rng.range (-params.rhythm.humanizeVelocity, params.rhythm.humanizeVelocity);
                const Tick moved = std::max ({ on + dt, Tick { 0 }, prevOn });
                off += moved - on;
                on = moved;
                prevOn = on;
            }

            std::vector<Note> notes = e.notes;
            std::uint16_t artic = e.artic;
            if (notes.empty())
            {
                const int s = std::clamp (params.pitch.pedalString, 0, std::max (0, strings - 1));
                Note n;
                n.string = s;
                n.midi = riff.instrument.openMidi.empty() ? 40 : riff.instrument.openMidi[static_cast<std::size_t> (s)];
                n.fret = 0;
                notes.push_back (n);
                artic = static_cast<std::uint16_t> (artic | PalmMute);
            }
            for (const auto& n : notes)
                out.notes.push_back ({ on, off, soundingMidi (n, artic, riff.instrument), clampVel (velocityFor (artic, pp) + dv), n.string, artic, idx });
        }

    std::stable_sort (out.notes.begin(), out.notes.end(), [] (const PerfNote& a, const PerfNote& b)
                      { return a.on != b.on ? a.on < b.on : a.string < b.string; });

    // A note ends at the latest when the next note on the same string begins.
    std::map<int, Tick> nextOn;
    for (auto it = out.notes.rbegin(); it != out.notes.rend(); ++it)
    {
        if (const auto f = nextOn.find (it->string); f != nextOn.end() && f->second > it->on)
            it->off = std::min (it->off, f->second);
        it->off = std::max (it->off, it->on + 1);
        nextOn[it->string] = it->on;
    }

    for (int k = 0; k < out.repeats; ++k)
        for (const auto& d : riff.drums)
            out.drums.push_back ({ swing.apply (d.onset + k * out.riffLength), d.voice, d.velocity });
    std::stable_sort (out.drums.begin(), out.drums.end(), [] (const PerfDrum& a, const PerfDrum& b) { return a.on < b.on; });
    return out;
}
}
