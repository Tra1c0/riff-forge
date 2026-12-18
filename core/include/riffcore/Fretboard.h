#pragma once

#include <cstdint>
#include <span>
#include <vector>

#include "riffcore/Model.h"
#include "riffcore/Params.h"

namespace riff
{
/** Cost weights of the fingering search; all PRAXIS. */
struct SolverWeights
{
    int shiftPerFret = 10;
    int spanPerFret = 4;
    int stringSkip = 3;
    int positionPerFret = 1;
    int openPedalBonus = 6;
    int splitChord = 8;
    int preferredPositionPerFret = 2;
};

struct SolveResult
{
    int cost = 0;
    int foldedNotes = 0;
    int reducedChords = 0;
};

/** Cheapest path through the string/fret candidates of every event (S-TABSOLVER). Sets string and fret of
    every note; folds unreachable tones by octaves and drops the highest chord tones until a grip exists.
    Events with frozen[i] != 0 keep their string and fret. */
SolveResult solveFretboard (std::vector<Event>&, const Instrument&, const PlayabilityParams&, const PitchParams&,
                            const TechniqueParams&, std::span<const std::uint8_t> frozen, Explanation&,
                            const SolverWeights& = {});
/** Node plus transition costs of solved events, as minimised by solveFretboard. */
int fingeringCost (std::span<const Event>, const PitchParams&, const SolverWeights& = {});
}
