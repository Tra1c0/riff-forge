#include "riffcore/Technique.h"

#include <cstdlib>
#include <string>

namespace riff
{
namespace
{
constexpr std::uint16_t kExclusive = SlideIn | HammerOn | PullOff | Bend | Pinch | Tap;

int barOf (std::span<const Bar> bars, Tick t)
{
    int idx = -1;
    for (std::size_t i = 0; i < bars.size(); ++i)
        if (bars[i].start <= t)
            idx = static_cast<int> (i);
    return idx;
}

bool single (const Event& e) { return e.notes.size() == 1; }
}

void decorateTechnique (std::vector<Event>& events, const TechniqueParams& t, Rng& rng, Explanation& ex,
                        std::span<const Bar> bars)
{
    // All rules and probabilities PRAXIS (phase 3 plan, P3.7); the research names no genre source.
    auto roll = [&rng] (int permille) { return permille > 0 && rng.chance (permille); };
    for (std::size_t i = 0; i < events.size(); ++i)
    {
        Event& e = events[i];
        const int bar = barOf (bars, e.onset);
        auto log = [&] (const char* name)
        {
            ex.push_back ({ "technique", std::string ("technique.") + name, "PRAXIS", bar, {} });
        };
        const Event* prev = i > 0 ? &events[i - 1] : nullptr;
        const bool pairOnString = prev != nullptr && single (e) && single (*prev)
                                  && e.notes[0].string >= 0 && e.notes[0].string == prev->notes[0].string;
        const int dist = pairOnString ? std::abs (e.notes[0].fret - prev->notes[0].fret) : 0;
        const Tick gap = prev != nullptr ? e.onset - prev->onset : 0;
        const bool free = (e.artic & kExclusive) == 0;

        // Slide into the note.
        if (free && pairOnString && e.notes[0].fret > 0 && prev->notes[0].fret > 0 && dist >= 1 && dist <= 5
            && gap >= kEighth && roll (t.slidePermille))
        {
            e.artic |= SlideIn;
            log ("slide");
        }
        // Hammer-on / pull-off.
        bool legatoNow = false;
        if ((e.artic & kExclusive) == 0 && pairOnString && dist >= 1 && dist <= 4 && gap <= kEighth
            && ! (e.artic & PalmMute) && ! (prev->artic & PalmMute) && roll (t.legatoPermille))
        {
            e.artic |= e.notes[0].fret > prev->notes[0].fret ? HammerOn : PullOff;
            legatoNow = true;
        }
        // Bend by one semitone.
        if ((e.artic & kExclusive) == 0 && e.role == Role::Break && single (e) && e.notes[0].fret >= 3
            && e.duration >= kQuarter && roll (t.bendPermille))
        {
            e.artic |= Bend;
            log ("bend");
        }
        // Pinch harmonic.
        if ((e.artic & kExclusive) == 0 && e.role == Role::Break && single (e) && e.notes[0].fret > 0
            && (e.artic & Accent) && ! (e.artic & PalmMute) && e.duration >= kEighth && roll (t.pinchPermille))
        {
            e.artic |= Pinch;
            log ("pinch");
        }
        // Dead note on a muted pedal.
        if (e.role == Role::Pedal && (e.artic & PalmMute) && ! (e.artic & Dead) && roll (t.deadPermille))
        {
            e.artic |= Dead;
            log ("dead");
        }
        // Tap instead of the hammer-on / pull-off of this round.
        if (legatoNow)
        {
            if (single (e) && e.notes[0].fret >= 12 && roll (t.tapPermille))
            {
                e.artic = static_cast<std::uint16_t> ((e.artic & ~(HammerOn | PullOff)) | Tap);
                log ("tap");
            }
            else
                log ((e.artic & HammerOn) ? "hammerOn" : "pullOff");
        }
    }
}
}
