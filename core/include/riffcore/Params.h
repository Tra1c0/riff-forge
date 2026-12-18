#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <vector>

#include "riffcore/Model.h"
#include "riffcore/Time.h"

namespace riff
{
/** Time feel from the kick/snare relation at a given tempo (S-GARZA2021). */
enum class Feel { Quarter, Half, Normal, Double, Triple, Quadruple, Sextuple, Octuple };
/** Riff types and their relation to the feel (S-GARZA2021). Auto lets the preset weights choose. */
enum class RiffType { Auto, StraightOpen, Breakdown, LongDurations, PedalTone, WeakBeatSyncopation,
                      Tremolo, Compound };
/** Rhythm from the cell library or from E(k,n) (S-TOUSSAINT2005). */
enum class RhythmSource { Cells, Euclid };
/** Seam of a polymetric cycle at the hypermeter boundary (S-LUCAS2018; working definitions, see plan note 7). */
enum class Seam { Cut, Pad, Blend };
/** Riff schemata (S-EASLEY2015), Loop over the hypermeter (S-LUCAS2018). */
enum class Schema { Auto, AAAB, ABB, AAPrime, Sequence, Loop };
/** Closing by lengthening (S-EASLEY2015). */
enum class Ending { None, Lengthen };
/** Melodic contour (S-HURON for regression and post-skip reversal). */
enum class Contour { Free, Ascending, Descending, Arch };
enum class ChordPlacement { None, Breaks, Accents, All };
/** Palm-mute placement (S-WIKI-THRASH, S-WIKI-DEATH). */
enum class PalmMuteRule { None, PedalOnly, AllButAccents, All };
/** Picking model; downpicking as a style trait (S-WIKI-THRASH). */
enum class PickingModel { Auto, Down, Alternate };
enum class SkillLevel { Beginner, Intermediate, Advanced, Custom };
/** Named, reversible variation operators. Rh* act on rhythm, Pi* on pitch. */
enum class OpId { RhRotate, RhDisplace, RhAugment, RhDiminish, RhFragment, RhSiorosSync, RhSiorosDesync,
                  PiSequence, PiInvert, PiRetrograde, PiAugment, PiFragment };

bool isRhythmOp (OpId);
bool isPitchOp (OpId);

// All numeric defaults below are PRAXIS (program defaults); presets override them with their own source.

struct GlobalParams
{
    std::string presetId;
    int bpm = 120;                                  // PRAXIS
    std::vector<TimeSig> barSigs { { 4, 4 } };      // PRAXIS; repeats over the bars (layoutBars)
    std::vector<int> grouping;                      // empty = default grouping per meter (P1.2)
    Feel feel = Feel::Normal;                       // PRAXIS
    int riffBars = 4;                               // PRAXIS, basis S-EASLEY2015 (riffs of >= 4 bars)
    int repeats = 4;                                // PRAXIS, basis S-EASLEY2015 (module ~4 repetitions)
    Instrument instrument = standardTuning (6);     // DEF
    bool operator== (const GlobalParams&) const = default;
};

struct RhythmParams
{
    RiffType riffType = RiffType::Auto;             // PRAXIS
    RiffType compoundA = RiffType::PedalTone;       // PRAXIS
    RiffType compoundB = RiffType::StraightOpen;    // PRAXIS
    Tick grid = kSixteenth;                         // PRAXIS (sixteenths)
    int densityPermille = -1;                       // -1 = not steered, the cells decide
    int syncopationTarget = -1;                     // LHL per bar (S-LHL); -1 = not steered
    int syncopationTolerance = 1;                   // PRAXIS
    RhythmSource source = RhythmSource::Cells;      // PRAXIS
    int euclidK = 5;                                // PRAXIS
    int euclidN = 16;                               // PRAXIS
    int euclidRotation = 0;                         // PRAXIS
    Tick cellLength = 0;                            // 0 = one bar
    int cellRepeatPermille = 500;                   // PRAXIS
    bool polymeter = false;                         // PRAXIS
    int cycleSteps = 23;                            // PRAXIS, basis S-LUCAS2018 (cycles of 6/7/9/23 beats)
    int cycleRotation = 0;                          // PRAXIS
    Seam seam = Seam::Cut;                          // PRAXIS, basis S-LUCAS2018
    int gallopPermille = 0;                         // PRAXIS
    int tremoloPermille = 0;                        // PRAXIS
    int restPermille = 0;                           // PRAXIS
    int accentPermille = 0;                         // PRAXIS
    int swingPermille = 0;                          // PRAXIS
    Tick swingUnit = kEighth;                       // PRAXIS
    int humanizeTicks = 0;                          // PRAXIS
    int humanizeVelocity = 0;                       // PRAXIS
    int variationStrength = 300;                    // PRAXIS
    std::vector<OpId> allowedOps { OpId::RhRotate, OpId::RhDisplace, OpId::RhFragment,
                                   OpId::RhSiorosSync, OpId::RhSiorosDesync };   // PRAXIS
    bool operator== (const RhythmParams&) const = default;
};

struct PitchParams
{
    int rootMidi = -1;                              // -1 = lowest open string
    std::string scaleId = "aeolian";                // PRAXIS, basis S-LILJA
    int outOfScalePermille = 0;                     // PRAXIS
    std::array<int, 12> intervalWeights { 1000, 1000, 1000, 1000, 1000, 1000,
                                          1000, 1000, 1000, 1000, 1000, 1000 };   // PRAXIS; 0 = forbidden
    std::array<int, 13> stepWeights { 300, 1000, 1000, 700, 700, 500, 400,
                                      400, 200, 200, 100, 100, 200 };             // PRAXIS
    int pedalPermille = 600;                        // PRAXIS, basis S-GARZA2021
    int pedalString = 0;                            // PRAXIS
    bool pedalOpen = true;                          // PRAXIS
    std::string chordId = "power5";                 // PRAXIS
    ChordPlacement chordOn = ChordPlacement::Breaks;   // PRAXIS
    int ambitusLow = 0;                             // PRAXIS
    int ambitusHigh = 12;                           // PRAXIS
    int positionFret = -1;                          // -1 = automatic
    Contour contour = Contour::Free;                // PRAXIS
    int regressionPermille = 300;                   // PRAXIS, basis S-HURON
    int postSkipReversalPermille = 500;             // PRAXIS, basis S-HURON
    int skipThreshold = 3;                          // PRAXIS
    int strongBeatStabilityPermille = 800;          // PRAXIS
    int cellLength = 4;                             // PRAXIS
    Tick holdTicks = kHalf;                         // PRAXIS
    int pitchCycleLength = 0;                       // 0 = same as the rhythm cycle
    bool callResponse = false;                      // PRAXIS, basis S-WIKI-FUNK
    std::vector<int> rootPlan { 0 };                // PRAXIS
    std::vector<int> sequencePlan { 0, 2 };         // PRAXIS
    std::vector<OpId> allowedOps { OpId::PiSequence, OpId::PiInvert, OpId::PiRetrograde, OpId::PiFragment };   // PRAXIS
    bool operator== (const PitchParams&) const = default;
};

struct TechniqueParams
{
    PalmMuteRule palmMute = PalmMuteRule::PedalOnly;   // PRAXIS
    bool openStrings = true;                        // PRAXIS
    int slidePermille = 0;                          // PRAXIS
    int bendPermille = 0;                           // PRAXIS
    int pinchPermille = 0;                          // PRAXIS
    int legatoPermille = 0;                         // PRAXIS
    int tapPermille = 0;                            // PRAXIS
    int deadPermille = 0;                           // PRAXIS
    PickingModel picking = PickingModel::Auto;      // PRAXIS
    bool operator== (const TechniqueParams&) const = default;
};

struct FormParams
{
    Schema schema = Schema::Auto;                   // PRAXIS
    Ending ending = Ending::None;                   // PRAXIS
    bool breakdown = false;                         // PRAXIS
    bool operator== (const FormParams&) const = default;
};

struct PlayabilityParams
{
    SkillLevel level = SkillLevel::Intermediate;    // PRAXIS
    int maxSpan = 4;                                // PRAXIS
    int maxFret = 15;                               // PRAXIS
    int maxShiftsPerBar = 2;                        // PRAXIS
    int maxDownpickNpsX10 = 60;                     // PRAXIS
    int maxAlternateNpsX10 = 120;                   // PRAXIS
    bool operator== (const PlayabilityParams&) const = default;
};

struct Params
{
    GlobalParams global;
    RhythmParams rhythm;
    PitchParams pitch;
    TechniqueParams technique;
    FormParams form;
    PlayabilityParams playability;
    bool operator== (const Params&) const = default;
};

/** Rhythm side and pitch side draw independently. */
struct SeedSet
{
    std::uint64_t rhythm = 1;
    std::uint64_t pitch = 1;
    bool operator== (const SeedSet&) const = default;
};

/** path in dot notation, e.g. "rhythm.euclidK". */
struct ParamIssue
{
    std::string path;
    std::string message;
    bool operator== (const ParamIssue&) const = default;
};

/** At most one issue per path; empty = valid. */
std::vector<ParamIssue> validate (const Params&);
/** Clamps or replaces every invalid value; validate (sanitize (p)) is always empty
    and sanitize (p) == p for valid p. */
Params sanitize (const Params&);
}
