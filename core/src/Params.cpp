#include "riffcore/Params.h"
#include "riffcore/Scales.h"

#include <algorithm>
#include <set>

namespace riff
{
bool isRhythmOp (OpId op)
{
    const int i = static_cast<int> (op);
    return i >= static_cast<int> (OpId::RhRotate) && i <= static_cast<int> (OpId::RhSiorosDesync);
}

bool isPitchOp (OpId op)
{
    const int i = static_cast<int> (op);
    return i >= static_cast<int> (OpId::PiSequence) && i <= static_cast<int> (OpId::PiFragment);
}

namespace
{
/** Checks every bound on a working copy and repairs it in place. validate and sanitize share
    this pass, so dependent bounds (euclidK <= euclidN, maxFret <= frets, ...) are always checked
    against the already repaired value and validate (sanitize (p)) is empty by construction. */
class Pass
{
public:
    explicit Pass (Params& p) : p_ (p) {}

    std::vector<ParamIssue> run()
    {
        global();
        rhythm();
        pitch();
        technique();
        form();
        playability();
        return std::move (issues_);
    }

private:
    Params& p_;
    std::vector<ParamIssue> issues_;
    std::set<std::string> paths_;

    void issue (const std::string& path, std::string message)
    {
        if (paths_.insert (path).second)
            issues_.push_back ({ path, std::move (message) });
    }

    void range (int& v, int lo, int hi, const std::string& path)
    {
        if (v < lo || v > hi)
        {
            issue (path, "must be in " + std::to_string (lo) + ".." + std::to_string (hi));
            v = std::clamp (v, lo, hi);
        }
    }

    void permille (int& v, const std::string& path) { range (v, 0, 1000, path); }

    template <class E>
    void enumValue (E& v, E last, E fallback, const std::string& path)
    {
        const int i = static_cast<int> (v);
        if (i < 0 || i > static_cast<int> (last))
        {
            issue (path, "unknown value");
            v = fallback;
        }
    }

    /** v must be a positive multiple of step (or 0 when zeroAllowed); rounds down. */
    void multipleOf (Tick& v, Tick step, bool zeroAllowed, const std::string& path)
    {
        if (v < 0 || (v == 0 && ! zeroAllowed))
        {
            issue (path, zeroAllowed ? "must be 0 or a multiple of rhythm.grid" : "must be a positive multiple of rhythm.grid");
            v = zeroAllowed ? 0 : step;
        }
        else if (v % step != 0)
        {
            issue (path, "must be a multiple of rhythm.grid");
            v -= v % step;
            if (v == 0 && ! zeroAllowed)
                v = step;
        }
    }

    template <std::size_t N>
    void weights (std::array<int, N>& w, const std::string& path)
    {
        bool bad = false;
        bool anyPositive = false;
        for (auto& x : w)
        {
            if (x < 0 || x > 10000)                  // PRAXIS
            {
                bad = true;
                x = std::clamp (x, 0, 10000);
            }
            anyPositive = anyPositive || x > 0;
        }
        if (! anyPositive)
        {
            bad = true;
            w.fill (1000);
        }
        if (bad)
            issue (path, "each weight must be in 0..10000 and at least one above 0");
    }

    void plan (std::vector<int>& v, const std::vector<int>& fallback, const std::string& path)
    {
        if (v.empty())
        {
            issue (path, "must not be empty");
            v = fallback;
            return;
        }
        for (auto& x : v)
        {
            if (x < -12 || x > 12)                   // PRAXIS: one octave either way
            {
                issue (path, "each value must be in -12..12");
                x = std::clamp (x, -12, 12);
            }
        }
    }

    void ops (std::vector<OpId>& v, bool (*kind) (OpId), const char* what, const std::string& path)
    {
        const auto bad = std::remove_if (v.begin(), v.end(), [kind] (OpId op) { return ! kind (op); });
        if (bad != v.end())
        {
            issue (path, std::string ("only ") + what + " operators are allowed");
            v.erase (bad, v.end());
        }
    }

    void global()
    {
        auto& g = p_.global;
        range (g.bpm, 30, 400, "global.bpm");                                   // PRAXIS

        if (g.barSigs.empty())
        {
            issue ("global.barSigs", "must not be empty");
            g.barSigs = { { 4, 4 } };
        }
        for (auto& s : g.barSigs)
        {
            if (! isValidTimeSig (s))                                           // DEF, see P1.2
            {
                issue ("global.barSigs", "each time signature needs num 1..32 and den 2, 4, 8 or 16");
                s = { 4, 4 };
            }
        }

        if (std::any_of (g.grouping.begin(), g.grouping.end(), [] (int x) { return x < 1 || x > 32; }))
        {
            issue ("global.grouping", "each group must be 1..32 beats");             // DEF: num range of P1.2
            g.grouping.clear();
        }

        enumValue (g.feel, Feel::Octuple, Feel::Normal, "global.feel");
        range (g.riffBars, 1, 32, "global.riffBars");                           // PRAXIS
        range (g.repeats, 1, 16, "global.repeats");                             // PRAXIS

        auto& inst = g.instrument;
        const int n = inst.strings();
        bool tuningOk = n >= 6 && n <= 8;                                       // design: 6 to 8 strings
        for (std::size_t i = 0; tuningOk && i < inst.openMidi.size(); ++i)
        {
            const int m = inst.openMidi[i];
            tuningOk = m >= 0 && m <= 127                                       // DEF: MIDI note range
                       && (i == 0 || m > inst.openMidi[i - 1]);
        }
        if (! tuningOk)
        {
            issue ("global.instrument.tuning", "needs 6 to 8 strings with ascending MIDI notes 0..127");
            inst.openMidi = standardTuning (n >= 6 && n <= 8 ? n : 6).openMidi;
        }
        range (inst.frets, 12, 30, "global.instrument.frets");                  // PRAXIS
    }

    void rhythm()
    {
        auto& r = p_.rhythm;
        const RhythmParams d;
        enumValue (r.riffType, RiffType::Compound, d.riffType, "rhythm.riffType");
        const auto compoundPart = [this] (RiffType& t, RiffType fallback, const std::string& path)
        {
            // A compound riff joins two concrete types; Auto and Compound itself have no rules of their own.
            const int i = static_cast<int> (t);
            if (i < static_cast<int> (RiffType::StraightOpen) || i > static_cast<int> (RiffType::Tremolo))
            {
                issue (path, "must be a concrete riff type (not Auto or Compound)");
                t = fallback;
            }
        };
        compoundPart (r.compoundA, d.compoundA, "rhythm.compoundA");
        compoundPart (r.compoundB, d.compoundB, "rhythm.compoundB");

        if (r.grid != kEighth && r.grid != kEighthTriplet && r.grid != kSixteenth && r.grid != kSixteenthTriplet
            && r.grid != k32nd)   // PRAXIS
        {
            issue ("rhythm.grid", "must be an eighth, eighth triplet, sixteenth, sixteenth triplet or 32nd");
            r.grid = kSixteenth;
        }

        range (r.densityPermille, -1, 1000, "rhythm.densityPermille");
        range (r.syncopationTarget, -1, 40, "rhythm.syncopationTarget");       // PRAXIS
        range (r.syncopationTolerance, 0, 40, "rhythm.syncopationTolerance");  // PRAXIS: same scale as the target
        enumValue (r.source, RhythmSource::Euclid, d.source, "rhythm.source");
        range (r.euclidN, 2, 64, "rhythm.euclidN");                            // PRAXIS
        range (r.euclidK, 1, r.euclidN, "rhythm.euclidK");                     // DEF: k <= n (S-TOUSSAINT2005)
        range (r.euclidRotation, 0, r.euclidN - 1, "rhythm.euclidRotation");   // DEF: rotation modulo n
        multipleOf (r.cellLength, r.grid, true, "rhythm.cellLength");
        permille (r.cellRepeatPermille, "rhythm.cellRepeatPermille");
        range (r.cycleSteps, 2, 256, "rhythm.cycleSteps");                     // PRAXIS
        range (r.cycleRotation, 0, r.cycleSteps - 1, "rhythm.cycleRotation");  // PRAXIS: below the cycle length
        enumValue (r.seam, Seam::Blend, d.seam, "rhythm.seam");
        permille (r.gallopPermille, "rhythm.gallopPermille");
        permille (r.tremoloPermille, "rhythm.tremoloPermille");
        permille (r.restPermille, "rhythm.restPermille");
        permille (r.accentPermille, "rhythm.accentPermille");
        permille (r.swingPermille, "rhythm.swingPermille");
        if (r.swingUnit != kEighth && r.swingUnit != kSixteenth)                            // PRAXIS: eighths or sixteenths
        {
            issue ("rhythm.swingUnit", "must be an eighth or a sixteenth");
            r.swingUnit = kEighth;
        }
        range (r.humanizeTicks, 0, kPpq / 16, "rhythm.humanizeTicks");                // PRAXIS
        range (r.humanizeVelocity, 0, 40, "rhythm.humanizeVelocity");          // PRAXIS
        range (r.variationStrength, 0, 1000, "rhythm.variationStrength");      // PRAXIS: permille scale
        ops (r.allowedOps, isRhythmOp, "rhythm", "rhythm.allowedOps");
    }

    void pitch()
    {
        auto& t = p_.pitch;
        const PitchParams d;
        if (t.rootMidi != -1 && (t.rootMidi < 12 || t.rootMidi > 88))             // PRAXIS
        {
            issue ("pitch.rootMidi", "must be -1 or in 12..88");
            t.rootMidi = -1;
        }
        if (findScale (t.scaleId) == nullptr)
        {
            issue ("pitch.scaleId", "unknown scale");
            t.scaleId = d.scaleId;
        }
        if (findChord (t.chordId) == nullptr)
        {
            issue ("pitch.chordId", "unknown chord shape");
            t.chordId = d.chordId;
        }
        permille (t.outOfScalePermille, "pitch.outOfScalePermille");
        weights (t.intervalWeights, "pitch.intervalWeights");
        weights (t.stepWeights, "pitch.stepWeights");
        permille (t.pedalPermille, "pitch.pedalPermille");
        range (t.pedalString, 0, p_.global.instrument.strings() - 1, "pitch.pedalString");
        enumValue (t.chordOn, ChordPlacement::All, d.chordOn, "pitch.chordOn");
        range (t.ambitusLow, -12, 24, "pitch.ambitusLow");                     // PRAXIS
        range (t.ambitusHigh, t.ambitusLow + 1, 36, "pitch.ambitusHigh");      // PRAXIS
        range (t.positionFret, -1, 24, "pitch.positionFret");                  // PRAXIS
        enumValue (t.contour, Contour::Arch, d.contour, "pitch.contour");
        permille (t.regressionPermille, "pitch.regressionPermille");
        permille (t.postSkipReversalPermille, "pitch.postSkipReversalPermille");
        range (t.skipThreshold, 1, 12, "pitch.skipThreshold");                 // PRAXIS
        permille (t.strongBeatStabilityPermille, "pitch.strongBeatStabilityPermille");
        range (t.cellLength, 1, 16, "pitch.cellLength");                       // PRAXIS
        multipleOf (t.holdTicks, p_.rhythm.grid, false, "pitch.holdTicks");
        range (t.pitchCycleLength, 0, 256, "pitch.pitchCycleLength");          // PRAXIS: as rhythm.cycleSteps
        plan (t.rootPlan, d.rootPlan, "pitch.rootPlan");
        plan (t.sequencePlan, d.sequencePlan, "pitch.sequencePlan");
        ops (t.allowedOps, isPitchOp, "pitch", "pitch.allowedOps");
    }

    void technique()
    {
        auto& q = p_.technique;
        const TechniqueParams d;
        enumValue (q.palmMute, PalmMuteRule::All, d.palmMute, "technique.palmMute");
        permille (q.slidePermille, "technique.slidePermille");
        permille (q.bendPermille, "technique.bendPermille");
        permille (q.pinchPermille, "technique.pinchPermille");
        permille (q.legatoPermille, "technique.legatoPermille");
        permille (q.tapPermille, "technique.tapPermille");
        permille (q.deadPermille, "technique.deadPermille");
        enumValue (q.picking, PickingModel::Alternate, d.picking, "technique.picking");
    }

    void form()
    {
        auto& f = p_.form;
        const FormParams d;
        enumValue (f.schema, Schema::Loop, d.schema, "form.schema");
        enumValue (f.ending, Ending::Lengthen, d.ending, "form.ending");
    }

    void playability()
    {
        auto& y = p_.playability;
        const PlayabilityParams d;
        enumValue (y.level, SkillLevel::Custom, d.level, "playability.level");
        range (y.maxSpan, 2, 7, "playability.maxSpan");                                       // PRAXIS
        range (y.maxFret, 5, p_.global.instrument.frets, "playability.maxFret");              // PRAXIS
        range (y.maxShiftsPerBar, 0, 8, "playability.maxShiftsPerBar");                       // PRAXIS
        range (y.maxDownpickNpsX10, 20, 120, "playability.maxDownpickNpsX10");                // PRAXIS
        range (y.maxAlternateNpsX10, 40, 240, "playability.maxAlternateNpsX10");              // PRAXIS
    }
};
}

std::vector<ParamIssue> validate (const Params& p)
{
    Params copy = p;
    return Pass (copy).run();
}

Params sanitize (const Params& p)
{
    Params copy = p;
    Pass (copy).run();
    return copy;
}
}
