#include "riffcore/Json.h"

#include <array>
#include <charconv>
#include <cstdint>
#include <iterator>
#include <type_traits>
#include <utility>

#include "riffcore/Legacy.h"
#include "riffcore/Recipe.h"

namespace riff
{
namespace
{
// ---------------------------------------------------------------------------
// Enumerator names. Every enum here is contiguous from 0; the name is the enumerator spelling.

template <class E> struct EnumTable;

template <class E> std::string nameOf (E e)
{
    const auto i = static_cast<std::size_t> (e);
    return i < std::size (EnumTable<E>::names) ? std::string (EnumTable<E>::names[i]) : std::string();
}

template <class E> std::optional<E> lookup (std::string_view s)
{
    for (std::size_t i = 0; i < std::size (EnumTable<E>::names); ++i)
        if (EnumTable<E>::names[i] == s)
            return static_cast<E> (i);
    return std::nullopt;
}

struct ArticName { Artic flag; const char* name; };
constexpr ArticName kArticNames[] = {
    { PalmMute, "PalmMute" }, { Accent, "Accent" }, { Staccato, "Staccato" }, { Dead, "Dead" },
    { SlideIn, "SlideIn" }, { HammerOn, "HammerOn" }, { PullOff, "PullOff" }, { Bend, "Bend" },
    { Pinch, "Pinch" }, { Tap, "Tap" }, { LetRing, "LetRing" }, { Harmonic, "Harmonic" } };
}

#define RIFF_ENUM(E, ...)                                                                    \
    namespace { template <> struct EnumTable<E> { static constexpr std::string_view names[] { __VA_ARGS__ }; }; } \
    std::string enumName (E e) { return nameOf (e); }                                        \
    template <> std::optional<E> enumFromName<E> (std::string_view s) { return lookup<E> (s); }

RIFF_ENUM (Feel, "Quarter", "Half", "Normal", "Double", "Triple", "Quadruple", "Sextuple", "Octuple")
RIFF_ENUM (RiffType, "Auto", "StraightOpen", "Breakdown", "LongDurations", "PedalTone", "WeakBeatSyncopation",
           "Tremolo", "Compound")
RIFF_ENUM (RhythmSource, "Cells", "Euclid")
RIFF_ENUM (Seam, "Cut", "Pad", "Blend")
RIFF_ENUM (Schema, "Auto", "AAAB", "ABB", "AAPrime", "Sequence", "Loop")
RIFF_ENUM (Ending, "None", "Lengthen")
RIFF_ENUM (Contour, "Free", "Ascending", "Descending", "Arch")
RIFF_ENUM (ChordPlacement, "None", "Breaks", "Accents", "All")
RIFF_ENUM (PalmMuteRule, "None", "PedalOnly", "AllButAccents", "All")
RIFF_ENUM (PickingModel, "Auto", "Down", "Alternate")
RIFF_ENUM (SkillLevel, "Beginner", "Intermediate", "Advanced", "Custom")
RIFF_ENUM (OpId, "RhRotate", "RhDisplace", "RhAugment", "RhDiminish", "RhFragment", "RhSiorosSync",
           "RhSiorosDesync", "PiSequence", "PiInvert", "PiRetrograde", "PiAugment", "PiFragment")
RIFF_ENUM (Stroke, "None", "Down", "Up")
RIFF_ENUM (Role, "Unassigned", "Pedal", "Root", "Break", "Chord")
RIFF_ENUM (DrumVoice, "Kick", "Snare", "HatClosed", "Crash")
RIFF_ENUM (Mode, "RhythmOnly", "PitchOnly", "Coupled")
RIFF_ENUM (EditKind, "TogglePalmMute", "ToggleAccent", "MakeRest", "Transpose")
#undef RIFF_ENUM

namespace
{
using Errors = std::vector<JsonError>;

std::string join (const std::string& path, std::string_view key)
{
    return path.empty() ? std::string (key) : path + "." + std::string (key);
}

std::string at (const std::string& path, std::size_t i) { return path + "[" + std::to_string (i) + "]"; }

// ---------------------------------------------------------------------------
// Writing

std::string sigText (const TimeSig& s) { return std::to_string (s.num) + "/" + std::to_string (s.den); }

Json instrumentJson (const Instrument& i)
{
    return Json { { "tuning", tuningText (i) }, { "frets", i.frets } };
}

template <class T> Json listJson (const std::vector<T>& v)
{
    Json a = Json::array();
    for (const auto& x : v)
        a.push_back (x);
    return a;
}

Json opsJson (const std::vector<OpId>& ops)
{
    Json a = Json::array();
    for (const auto op : ops)
        a.push_back (enumName (op));
    return a;
}

Json barSigsJson (const std::vector<TimeSig>& sigs)
{
    Json a = Json::array();
    for (const auto& s : sigs)
        a.push_back (sigText (s));
    return a;
}

Json articJson (std::uint16_t artic)
{
    Json a = Json::array();
    for (const auto& n : kArticNames)
        if ((artic & n.flag) != 0)
            a.push_back (n.name);
    return a;
}

// ---------------------------------------------------------------------------
// Reading

/** Reads the keys of one JSON object into struct fields and reports keys nobody asked for. */
class Obj
{
public:
    Obj (const Json& j, std::string path, Errors& errors) : json (j), path_ (std::move (path)), errors_ (errors)
    {
        if (! j.is_object())
        {
            errors_.push_back ({ path_, "expected an object" });
            valid_ = false;
        }
    }

    template <class T> void field (std::string_view key, T& out);

    void markSeen (std::string_view key) { seen_.emplace_back (key); }

    void finish()
    {
        if (! valid_)
            return;
        for (auto it = json.begin(); it != json.end(); ++it)
        {
            bool known = false;
            for (const auto& k : seen_)
                known = known || k == it.key();
            if (! known)
                errors_.push_back ({ join (path_, it.key()), "unknown key" });
        }
    }

private:
    const Json& json;
    std::string path_;
    Errors& errors_;
    std::vector<std::string> seen_;
    bool valid_ = true;
};

void fail (Errors& e, const std::string& path, std::string message) { e.push_back ({ path, std::move (message) }); }

template <class T> requires (std::is_integral_v<T> && ! std::is_same_v<T, bool>)
void read (const Json& j, T& out, const std::string& path, Errors& e)
{
    if (! j.is_number_integer())
        return fail (e, path, "expected an integer");
    bool inRange = false;
    if (j.is_number_unsigned())
    {
        const auto v = j.get<std::uint64_t>();
        inRange = std::in_range<T> (v);
        if (inRange)
            out = static_cast<T> (v);
    }
    else
    {
        const auto v = j.get<std::int64_t>();
        inRange = std::in_range<T> (v);
        if (inRange)
            out = static_cast<T> (v);
    }
    if (! inRange)
        fail (e, path, "number out of range");
}

void read (const Json& j, bool& out, const std::string& path, Errors& e)
{
    if (! j.is_boolean())
        return fail (e, path, "expected true or false");
    out = j.get<bool>();
}

void read (const Json& j, std::string& out, const std::string& path, Errors& e)
{
    if (! j.is_string())
        return fail (e, path, "expected a string");
    out = j.get<std::string>();
}

template <class E> requires std::is_enum_v<E>
void read (const Json& j, E& out, const std::string& path, Errors& e)
{
    if (! j.is_string())
        return fail (e, path, "expected an enumerator name as text");
    const auto v = enumFromName<E> (j.get<std::string>());
    if (! v)
        return fail (e, path, "unknown value '" + j.get<std::string>() + "'");
    out = *v;
}

void read (const Json& j, TimeSig& out, const std::string& path, Errors& e)
{
    if (! j.is_string())
        return fail (e, path, "expected a time signature like \"7/8\"");
    const auto s = j.get<std::string>();
    const char* const end = s.data() + s.size();
    TimeSig sig;
    auto r = std::from_chars (s.data(), end, sig.num);
    if (r.ec != std::errc() || r.ptr == end || *r.ptr != '/')
        return fail (e, path, "expected a time signature like \"7/8\"");
    r = std::from_chars (r.ptr + 1, end, sig.den);
    if (r.ec != std::errc() || r.ptr != end)
        return fail (e, path, "expected a time signature like \"7/8\"");
    if (! isValidTimeSig (sig))
        return fail (e, path, "invalid time signature (denominator 2, 4, 8 or 16; numerator 1..32)");
    out = sig;
}

void read (const Json&, Step&, const std::string&, Errors&);
template <class T> void readList (const Json& j, std::vector<T>& out, const std::string& path, Errors& e);
template <class T, std::size_t N> void read (const Json& j, std::array<T, N>& out, const std::string& path, Errors& e);

template <class T> void read (const Json& j, std::vector<T>& out, const std::string& path, Errors& e)
{
    readList (j, out, path, e);
}

void read (const Json& j, std::map<std::string, std::string>& out, const std::string& path, Errors& e)
{
    if (! j.is_object())
        return fail (e, path, "expected an object");
    std::map<std::string, std::string> tmp;
    for (auto it = j.begin(); it != j.end(); ++it)
        read (it.value(), tmp[it.key()], join (path, it.key()), e);
    out = std::move (tmp);
}

void read (const Json& j, Instrument& out, const std::string& path, Errors& e)
{
    Obj o (j, path, e);
    if (! j.is_object())
        return;
    std::string tuning = tuningText (out);
    o.field ("tuning", tuning);
    o.field ("frets", out.frets);
    o.finish();
    if (tuning.empty())
    {
        out.openMidi.clear();
        return;
    }
    if (const auto parsed = parseTuning (tuning))
        out.openMidi = parsed->openMidi;
    else
        fail (e, join (path, "tuning"), "not a tuning like \"E2 A2 D3 G3 B3 E4\"");
}

void read (const Json& j, Bar& out, const std::string& path, Errors& e)
{
    Obj o (j, path, e);
    o.field ("sig", out.sig);
    o.field ("start", out.start);
    o.finish();
}

void read (const Json& j, Note& out, const std::string& path, Errors& e)
{
    Obj o (j, path, e);
    o.field ("midi", out.midi);
    o.field ("string", out.string);
    o.field ("fret", out.fret);
    o.finish();
}

void readArtic (const Json& j, std::uint16_t& out, const std::string& path, Errors& e)
{
    if (! j.is_array())
        return fail (e, path, "expected a list of articulation names");
    std::uint16_t flags = 0;
    for (std::size_t i = 0; i < j.size(); ++i)
    {
        const std::string p = at (path, i);
        if (! j[i].is_string())
        {
            fail (e, p, "expected an articulation name");
            continue;
        }
        const auto name = j[i].get<std::string>();
        bool found = false;
        for (const auto& n : kArticNames)
            if (name == n.name)
            {
                flags = static_cast<std::uint16_t> (flags | n.flag);
                found = true;
            }
        if (! found)
            fail (e, p, "unknown articulation '" + name + "'");
    }
    out = flags;
}

void read (const Json& j, Event& out, const std::string& path, Errors& e)
{
    Obj o (j, path, e);
    o.field ("onset", out.onset);
    o.field ("duration", out.duration);
    o.field ("notes", out.notes);
    if (j.is_object() && j.contains ("artic"))
        readArtic (j["artic"], out.artic, join (path, "artic"), e);
    o.field ("stroke", out.stroke);
    o.field ("role", out.role);
    o.field ("slot", out.slot);
    o.markSeen ("artic");
    o.finish();
}

void read (const Json& j, DrumHit& out, const std::string& path, Errors& e)
{
    Obj o (j, path, e);
    o.field ("onset", out.onset);
    o.field ("voice", out.voice);
    o.field ("velocity", out.velocity);
    o.finish();
}

void read (const Json& j, ExplainEntry& out, const std::string& path, Errors& e)
{
    Obj o (j, path, e);
    o.field ("stage", out.stage);
    o.field ("ruleId", out.ruleId);
    o.field ("source", out.source);
    o.field ("bar", out.bar);
    o.field ("args", out.args);
    o.finish();
}

template <class T> void readList (const Json& j, std::vector<T>& out, const std::string& path, Errors& e)
{
    if (! j.is_array())
        return fail (e, path, "expected a list");
    std::vector<T> tmp (j.size());
    for (std::size_t i = 0; i < j.size(); ++i)
        read (j[i], tmp[i], at (path, i), e);
    out = std::move (tmp);
}

template <class T, std::size_t N> void read (const Json& j, std::array<T, N>& out, const std::string& path, Errors& e)
{
    if (! j.is_array())
        return fail (e, path, "expected a list");
    if (j.size() != N)
        return fail (e, path, "expected exactly " + std::to_string (N) + " values");
    for (std::size_t i = 0; i < N; ++i)
        read (j[i], out[i], at (path, i), e);
}

void read (const Json&, GlobalParams&, const std::string&, Errors&);
void read (const Json&, RhythmParams&, const std::string&, Errors&);
void read (const Json&, PitchParams&, const std::string&, Errors&);
void read (const Json&, TechniqueParams&, const std::string&, Errors&);
void read (const Json&, FormParams&, const std::string&, Errors&);
void read (const Json&, PlayabilityParams&, const std::string&, Errors&);
void read (const Json&, Params&, const std::string&, Errors&);
void read (const Json&, SeedSet&, const std::string&, Errors&);
void read (const Json&, Request&, const std::string&, Errors&);
void read (const Json&, Recipe&, const std::string&, Errors&);

template <class T> void Obj::field (std::string_view key, T& out)
{
    seen_.emplace_back (key);
    if (! valid_)
        return;
    const auto it = json.find (key);
    if (it != json.end())
        read (*it, out, join (path_, key), errors_);
}

void read (const Json& j, GlobalParams& g, const std::string& path, Errors& e)
{
    Obj o (j, path, e);
    o.field ("presetId", g.presetId);
    o.field ("bpm", g.bpm);
    o.field ("barSigs", g.barSigs);
    o.field ("grouping", g.grouping);
    o.field ("feel", g.feel);
    o.field ("riffBars", g.riffBars);
    o.field ("repeats", g.repeats);
    o.field ("instrument", g.instrument);
    o.finish();
}

void read (const Json& j, RhythmParams& r, const std::string& path, Errors& e)
{
    Obj o (j, path, e);
    o.field ("riffType", r.riffType);
    o.field ("compoundA", r.compoundA);
    o.field ("compoundB", r.compoundB);
    o.field ("grid", r.grid);
    o.field ("densityPermille", r.densityPermille);
    o.field ("syncopationTarget", r.syncopationTarget);
    o.field ("syncopationTolerance", r.syncopationTolerance);
    o.field ("source", r.source);
    o.field ("euclidK", r.euclidK);
    o.field ("euclidN", r.euclidN);
    o.field ("euclidRotation", r.euclidRotation);
    o.field ("cellLength", r.cellLength);
    o.field ("cellRepeatPermille", r.cellRepeatPermille);
    o.field ("polymeter", r.polymeter);
    o.field ("cycleSteps", r.cycleSteps);
    o.field ("cycleRotation", r.cycleRotation);
    o.field ("seam", r.seam);
    o.field ("gallopPermille", r.gallopPermille);
    o.field ("tremoloPermille", r.tremoloPermille);
    o.field ("restPermille", r.restPermille);
    o.field ("accentPermille", r.accentPermille);
    o.field ("swingPermille", r.swingPermille);
    o.field ("swingUnit", r.swingUnit);
    o.field ("humanizeTicks", r.humanizeTicks);
    o.field ("humanizeVelocity", r.humanizeVelocity);
    o.field ("variationStrength", r.variationStrength);
    o.field ("allowedOps", r.allowedOps);
    o.finish();
}

void read (const Json& j, PitchParams& p, const std::string& path, Errors& e)
{
    Obj o (j, path, e);
    o.field ("rootMidi", p.rootMidi);
    o.field ("scaleId", p.scaleId);
    o.field ("outOfScalePermille", p.outOfScalePermille);
    o.field ("intervalWeights", p.intervalWeights);
    o.field ("stepWeights", p.stepWeights);
    o.field ("pedalPermille", p.pedalPermille);
    o.field ("pedalString", p.pedalString);
    o.field ("pedalOpen", p.pedalOpen);
    o.field ("chordId", p.chordId);
    o.field ("chordOn", p.chordOn);
    o.field ("ambitusLow", p.ambitusLow);
    o.field ("ambitusHigh", p.ambitusHigh);
    o.field ("positionFret", p.positionFret);
    o.field ("contour", p.contour);
    o.field ("regressionPermille", p.regressionPermille);
    o.field ("postSkipReversalPermille", p.postSkipReversalPermille);
    o.field ("skipThreshold", p.skipThreshold);
    o.field ("strongBeatStabilityPermille", p.strongBeatStabilityPermille);
    o.field ("cellLength", p.cellLength);
    o.field ("holdTicks", p.holdTicks);
    o.field ("pitchCycleLength", p.pitchCycleLength);
    o.field ("callResponse", p.callResponse);
    o.field ("rootPlan", p.rootPlan);
    o.field ("sequencePlan", p.sequencePlan);
    o.field ("allowedOps", p.allowedOps);
    o.finish();
}

void read (const Json& j, TechniqueParams& t, const std::string& path, Errors& e)
{
    Obj o (j, path, e);
    o.field ("palmMute", t.palmMute);
    o.field ("openStrings", t.openStrings);
    o.field ("slidePermille", t.slidePermille);
    o.field ("bendPermille", t.bendPermille);
    o.field ("pinchPermille", t.pinchPermille);
    o.field ("legatoPermille", t.legatoPermille);
    o.field ("tapPermille", t.tapPermille);
    o.field ("deadPermille", t.deadPermille);
    o.field ("picking", t.picking);
    o.finish();
}

void read (const Json& j, FormParams& f, const std::string& path, Errors& e)
{
    Obj o (j, path, e);
    o.field ("schema", f.schema);
    o.field ("ending", f.ending);
    o.field ("breakdown", f.breakdown);
    o.finish();
}

void read (const Json& j, PlayabilityParams& p, const std::string& path, Errors& e)
{
    Obj o (j, path, e);
    o.field ("level", p.level);
    o.field ("maxSpan", p.maxSpan);
    o.field ("maxFret", p.maxFret);
    o.field ("maxShiftsPerBar", p.maxShiftsPerBar);
    o.field ("maxDownpickNpsX10", p.maxDownpickNpsX10);
    o.field ("maxAlternateNpsX10", p.maxAlternateNpsX10);
    o.finish();
}

void read (const Json& j, Params& p, const std::string& path, Errors& e)
{
    Obj o (j, path, e);
    o.field ("global", p.global);
    o.field ("rhythm", p.rhythm);
    o.field ("pitch", p.pitch);
    o.field ("technique", p.technique);
    o.field ("form", p.form);
    o.field ("playability", p.playability);
    o.finish();
}

void read (const Json& j, Riff& r, const std::string& path, Errors& e)
{
    Obj o (j, path, e);
    o.field ("engineVersion", r.engineVersion);
    o.field ("bars", r.bars);
    o.field ("events", r.events);
    o.field ("drums", r.drums);
    o.field ("instrument", r.instrument);
    o.field ("bpm", r.bpm);
    o.field ("explanation", r.explanation);
    o.finish();
}

void read (const Json& j, SeedSet& out, const std::string& path, Errors& e)
{
    Obj o (j, path, e);
    o.field ("rhythm", out.rhythm);
    o.field ("pitch", out.pitch);
    o.finish();
}

void read (const Json& j, Request& out, const std::string& path, Errors& e)
{
    Obj o (j, path, e);
    o.field ("mode", out.mode);
    o.field ("params", out.params);
    o.field ("seeds", out.seeds);
    o.finish();
}

void read (const Json& j, Step& out, const std::string& path, Errors& e)
{
    Obj o (j, path, e);
    std::string type;
    o.field ("type", type);
    if (type == "regen")
    {
        RegenStep s;
        o.field ("rhythm", s.scope.rhythm);
        o.field ("pitch", s.scope.pitch);
        o.field ("bar", s.scope.bar);
        o.field ("seed", s.seed);
        out = s;
    }
    else if (type == "variation")
    {
        VariationStep s;
        o.field ("op", s.op.id);
        o.field ("a", s.op.a);
        o.field ("slot", s.slot);
        out = s;
    }
    else if (type == "edit")
    {
        EditStep s;
        o.field ("kind", s.kind);
        o.field ("event", s.eventIndex);
        o.field ("value", s.value);
        out = s;
    }
    else
        return fail (e, join (path, "type"), "expected \"regen\", \"variation\" or \"edit\"");
    o.finish();
}

void read (const Json& j, Recipe& out, const std::string& path, Errors& e)
{
    Obj o (j, path, e);
    o.field ("base", out.base);
    o.field ("steps", out.steps);
    o.finish();
}

/** Everything the app relies on when it shows a riff from a file: structure, tempo, bars, instrument, drums. */
bool cachedRiffUsable (const Riff& r)
{
    constexpr std::size_t kMaxBars = 64;                               // PRAXIS: global.riffBars is at most 32
    if (r.bpm < 30 || r.bpm > 400 || r.bars.empty() || r.bars.size() > kMaxBars)       // same range as global.bpm
        return false;
    for (const auto& b : r.bars)
        if (! isValidTimeSig (b.sig))
            return false;
    const int strings = r.instrument.strings();
    if (strings < 6 || strings > 8 || r.instrument.frets < 12 || r.instrument.frets > 30)   // as validate()
        return false;
    for (std::size_t i = 0; i < r.instrument.openMidi.size(); ++i)
        if (r.instrument.openMidi[i] < 0 || r.instrument.openMidi[i] > 127
            || (i > 0 && r.instrument.openMidi[i] <= r.instrument.openMidi[i - 1]))
            return false;
    if (! checkInvariants (r).empty())
        return false;
    const Tick length = r.length();
    for (const auto& d : r.drums)
        if (d.onset < 0 || d.onset >= length)
            return false;
    return true;
}

void read (const Json& j, ProjectFile& out, const std::string& path, Errors& e)
{
    Obj o (j, path, e);
    if (! j.is_object())
        return;
    std::string format;
    int version = 0;
    o.field ("format", format);
    if (format != "riff-forge-project")
        return fail (e, "format", "expected \"riff-forge-project\"");
    o.field ("version", version);
    if (version != 1 && version != 2)       // 1: 960 ticks per quarter note, scaled after reading
        return fail (e, "version", "unsupported project version");
    o.field ("engineVersion", out.engineVersion);
    o.field ("presetId", out.presetId);
    if (! j.contains ("recipe"))
        return fail (e, "recipe", "missing");
    out.recipe = {};
    o.field ("recipe", out.recipe);
    out.cachedRiff.reset();
    out.cachedRiffDropped = false;
    o.markSeen ("cachedRiff");
    if (const auto it = j.find ("cachedRiff"); it != j.end())
    {
        // A damaged cache must not take the recipe down with it: drop it and say so.
        Errors local;
        Riff r;
        read (*it, r, "cachedRiff", local);
        if (version == 1)
            scaleLegacyTicks (r);
        if (local.empty() && cachedRiffUsable (r))
            out.cachedRiff = std::move (r);
        else
            out.cachedRiffDropped = true;
    }
    o.finish();
    if (version == 1)
        scaleLegacyTicks (out.recipe);
}

template <class T> bool load (const Json& j, T& out, Errors& errors)
{
    const auto before = errors.size();
    try
    {
        T tmp = out;
        read (j, tmp, {}, errors);
        if (errors.size() == before)
        {
            out = std::move (tmp);
            return true;
        }
    }
    catch (...)
    {
        errors.push_back ({ {}, "unexpected failure while reading JSON" });
    }
    return false;
}

void flattenInto (const Json& j, const std::string& path, std::map<std::string, Json>& out)
{
    if (j.is_object() && ! j.empty())
    {
        for (auto it = j.begin(); it != j.end(); ++it)
            flattenInto (it.value(), join (path, it.key()), out);
        return;
    }
    out[path] = j;
}
}

Json toJson (const Params& p)
{
    Json j = Json::object();
    j["global"] = { { "presetId", p.global.presetId }, { "bpm", p.global.bpm },
                    { "barSigs", barSigsJson (p.global.barSigs) }, { "grouping", listJson (p.global.grouping) },
                    { "feel", enumName (p.global.feel) }, { "riffBars", p.global.riffBars },
                    { "repeats", p.global.repeats }, { "instrument", instrumentJson (p.global.instrument) } };
    const auto& r = p.rhythm;
    j["rhythm"] = { { "riffType", enumName (r.riffType) }, { "compoundA", enumName (r.compoundA) },
                    { "compoundB", enumName (r.compoundB) }, { "grid", r.grid },
                    { "densityPermille", r.densityPermille }, { "syncopationTarget", r.syncopationTarget },
                    { "syncopationTolerance", r.syncopationTolerance }, { "source", enumName (r.source) },
                    { "euclidK", r.euclidK }, { "euclidN", r.euclidN }, { "euclidRotation", r.euclidRotation },
                    { "cellLength", r.cellLength }, { "cellRepeatPermille", r.cellRepeatPermille },
                    { "polymeter", r.polymeter }, { "cycleSteps", r.cycleSteps },
                    { "cycleRotation", r.cycleRotation }, { "seam", enumName (r.seam) },
                    { "gallopPermille", r.gallopPermille }, { "tremoloPermille", r.tremoloPermille },
                    { "restPermille", r.restPermille }, { "accentPermille", r.accentPermille },
                    { "swingPermille", r.swingPermille }, { "swingUnit", r.swingUnit },
                    { "humanizeTicks", r.humanizeTicks }, { "humanizeVelocity", r.humanizeVelocity },
                    { "variationStrength", r.variationStrength }, { "allowedOps", opsJson (r.allowedOps) } };
    const auto& q = p.pitch;
    Json interval = Json::array();
    for (const int w : q.intervalWeights)
        interval.push_back (w);
    Json step = Json::array();
    for (const int w : q.stepWeights)
        step.push_back (w);
    j["pitch"] = { { "rootMidi", q.rootMidi }, { "scaleId", q.scaleId },
                   { "outOfScalePermille", q.outOfScalePermille }, { "intervalWeights", interval },
                   { "stepWeights", step }, { "pedalPermille", q.pedalPermille },
                   { "pedalString", q.pedalString }, { "pedalOpen", q.pedalOpen }, { "chordId", q.chordId },
                   { "chordOn", enumName (q.chordOn) }, { "ambitusLow", q.ambitusLow },
                   { "ambitusHigh", q.ambitusHigh }, { "positionFret", q.positionFret },
                   { "contour", enumName (q.contour) }, { "regressionPermille", q.regressionPermille },
                   { "postSkipReversalPermille", q.postSkipReversalPermille },
                   { "skipThreshold", q.skipThreshold },
                   { "strongBeatStabilityPermille", q.strongBeatStabilityPermille },
                   { "cellLength", q.cellLength }, { "holdTicks", q.holdTicks },
                   { "pitchCycleLength", q.pitchCycleLength }, { "callResponse", q.callResponse },
                   { "rootPlan", listJson (q.rootPlan) }, { "sequencePlan", listJson (q.sequencePlan) },
                   { "allowedOps", opsJson (q.allowedOps) } };
    const auto& t = p.technique;
    j["technique"] = { { "palmMute", enumName (t.palmMute) }, { "openStrings", t.openStrings },
                       { "slidePermille", t.slidePermille }, { "bendPermille", t.bendPermille },
                       { "pinchPermille", t.pinchPermille }, { "legatoPermille", t.legatoPermille },
                       { "tapPermille", t.tapPermille }, { "deadPermille", t.deadPermille },
                       { "picking", enumName (t.picking) } };
    j["form"] = { { "schema", enumName (p.form.schema) }, { "ending", enumName (p.form.ending) },
                  { "breakdown", p.form.breakdown } };
    const auto& pl = p.playability;
    j["playability"] = { { "level", enumName (pl.level) }, { "maxSpan", pl.maxSpan }, { "maxFret", pl.maxFret },
                         { "maxShiftsPerBar", pl.maxShiftsPerBar }, { "maxDownpickNpsX10", pl.maxDownpickNpsX10 },
                         { "maxAlternateNpsX10", pl.maxAlternateNpsX10 } };
    return j;
}

Json toJson (const Riff& r)
{
    Json bars = Json::array();
    for (const auto& b : r.bars)
        bars.push_back ({ { "sig", sigText (b.sig) }, { "start", b.start } });

    Json events = Json::array();
    for (const auto& e : r.events)
    {
        Json notes = Json::array();
        for (const auto& n : e.notes)
            notes.push_back ({ { "midi", n.midi }, { "string", n.string }, { "fret", n.fret } });
        events.push_back ({ { "onset", e.onset }, { "duration", e.duration }, { "notes", notes },
                            { "artic", articJson (e.artic) }, { "stroke", enumName (e.stroke) },
                            { "role", enumName (e.role) }, { "slot", e.slot } });
    }

    Json drums = Json::array();
    for (const auto& d : r.drums)
        drums.push_back ({ { "onset", d.onset }, { "voice", enumName (d.voice) }, { "velocity", d.velocity } });

    Json explanation = Json::array();
    for (const auto& x : r.explanation)
    {
        Json args = Json::object();
        for (const auto& [k, v] : x.args)
            args[k] = v;
        explanation.push_back ({ { "stage", x.stage }, { "ruleId", x.ruleId }, { "source", x.source },
                                 { "bar", x.bar }, { "args", args } });
    }

    Json j = Json::object();
    j["engineVersion"] = r.engineVersion;
    j["bars"] = bars;
    j["events"] = events;
    j["drums"] = drums;
    j["instrument"] = instrumentJson (r.instrument);
    j["bpm"] = r.bpm;
    j["explanation"] = explanation;
    return j;
}

bool fromJson (const Json& j, Params& out, std::vector<JsonError>& errors) { return load (j, out, errors); }
bool fromJson (const Json& j, Riff& out, std::vector<JsonError>& errors) { return load (j, out, errors); }

Json toJson (const ProjectFile& f)
{
    const auto& base = f.recipe.base;
    Json steps = Json::array();
    for (const auto& step : f.recipe.steps)
    {
        Json j = Json::object();
        if (const auto* r = std::get_if<RegenStep> (&step))
            j = { { "type", "regen" }, { "rhythm", r->scope.rhythm }, { "pitch", r->scope.pitch },
                  { "bar", r->scope.bar }, { "seed", r->seed } };
        else if (const auto* v = std::get_if<VariationStep> (&step))
            j = { { "type", "variation" }, { "op", enumName (v->op.id) }, { "a", v->op.a }, { "slot", v->slot } };
        else if (const auto* d = std::get_if<EditStep> (&step))
            j = { { "type", "edit" }, { "kind", enumName (d->kind) }, { "event", d->eventIndex }, { "value", d->value } };
        steps.push_back (std::move (j));
    }
    Json j = Json::object();
    j["format"] = "riff-forge-project";
    j["version"] = 2;
    j["engineVersion"] = f.engineVersion;
    j["presetId"] = f.presetId;
    j["recipe"] = { { "base", { { "mode", enumName (base.mode) }, { "params", toJson (base.params) },
                                { "seeds", { { "rhythm", base.seeds.rhythm }, { "pitch", base.seeds.pitch } } } } },
                    { "steps", steps } };
    if (f.cachedRiff)
        j["cachedRiff"] = toJson (*f.cachedRiff);
    return j;
}

bool fromJson (const Json& j, ProjectFile& out, std::vector<JsonError>& errors) { return load (j, out, errors); }

std::map<std::string, Json> flatten (const Json& j)
{
    std::map<std::string, Json> out;
    flattenInto (j, {}, out);
    return out;
}
}
