#pragma once

#include <vector>

#include "riffcore/Model.h"
#include "riffcore/Params.h"

namespace riff
{
/** ceil (kPpq * bpm * 10 / (60 * npsX10)), integer arithmetic. */
Tick minIoiTicks (int bpm, int npsX10);
/** Limits per skill level (PRAXIS); Custom returns the Intermediate values with level = Custom. */
PlayabilityParams playabilityDefaults (SkillLevel);
/** Stroke per event: Down, Alternate, or Auto (alternate only inside runs faster than the downpick limit).
    Events with HammerOn, PullOff, Tap or SlideIn get Stroke::None. */
void assignPicking (std::vector<Event>&, int bpm, const TechniqueParams&, const PlayabilityParams&);

enum class ViolationKind { Span, MaxFret, DownpickSpeed, AlternateSpeed, Unsolved, ShiftsPerBar };

struct Violation
{
    ViolationKind kind;
    int bar = 0;
    int eventIndex = 0;
};

struct PlayabilityReport
{
    int cost = 0;
    int noteEvents = 0;
    int maxSpan = 0;
    int maxFret = 0;
    int maxShiftsInBar = 0;
    int peakNpsX10 = 0;
    std::vector<Violation> violations;
    /** No violation other than ShiftsPerBar. */
    bool playable() const;
    /** cost / max (1, noteEvents). */
    double costPerNote() const;
};

PlayabilityReport analyzePlayability (const Riff&, const Params&);
}
