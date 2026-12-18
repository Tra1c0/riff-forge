#include "riffcore/RiffTypes.h"

#include <algorithm>
#include <map>

#include "riffcore/Json.h"
#include "riffcore/MetricWeights.h"

namespace riff
{
namespace
{
ExplainEntry entry (std::string ruleId, std::string source)
{
    return { "rhythm", std::move (ruleId), std::move (source), -1, {} };
}
}

RiffType chooseRiffType (const Preset& preset, const Params& params, Rng& rng, Explanation& ex)
{
    if (params.form.breakdown)
    {
        ex.push_back (entry ("type.breakdownGenerator", "S-GARZA2021"));
        return RiffType::Breakdown;
    }
    const Feel feel = params.global.feel;
    if (params.rhythm.riffType != RiffType::Auto)
    {
        auto e = entry ("type.chosen", preset.sourceOf ("rhythm.riffType"));
        e.args["type"] = enumName (params.rhythm.riffType);
        e.args["feel"] = enumName (feel);
        ex.push_back (std::move (e));
        return params.rhythm.riffType;
    }

    std::map<RiffType, int> weights;
    bool summed = false;
    if (const auto it = preset.riffTypeWeights.find (feel); it != preset.riffTypeWeights.end())
        weights = it->second;
    else
    {
        // PRAXIS: without weights for this feel, the weights of all feels are added up.
        summed = true;
        for (const auto& [f, m] : preset.riffTypeWeights)
            for (const auto& [t, w] : m)
                weights[t] += w;
        ex.push_back (entry ("type.noWeightsForFeel", "PRAXIS"));
    }
    std::vector<RiffType> types;
    std::vector<int> ws;
    for (const auto& [t, w] : weights)
        if (t != RiffType::Auto)
        {
            types.push_back (t);
            ws.push_back (w);
        }
    RiffType chosen = RiffType::PedalTone;    // PRAXIS fallback without any weight
    std::string source = "PRAXIS";
    int sum = 0;
    for (const int w : ws)
        sum += std::max (0, w);
    if (sum > 0)
    {
        chosen = types[rng.pick (ws)];
        if (! summed)
            source = preset.sourceOf ("riffTypeWeights." + enumName (feel) + "." + enumName (chosen));
    }
    auto e = entry ("type.chosen", source);
    e.args["type"] = enumName (chosen);
    e.args["feel"] = enumName (feel);
    ex.push_back (std::move (e));
    return chosen;
}

TypeRules rulesFor (RiffType t)
{
    // Feature mapping S-GARZA2021 (research section 1); numbers PRAXIS.
    TypeRules r;
    switch (t)
    {
        case RiffType::StraightOpen: r.open = true; break;
        case RiffType::Breakdown: r.staccatoBeforeGap = true; r.kickUnison = true; break;
        case RiffType::LongDurations: r.open = true; r.minDuration = kHalf; break;
        case RiffType::Tremolo: r.everyGridStep = true; break;
        default: break;
    }
    return r;
}

void applyTypeRules (PatternSpan& p, RiffType type, const SteerContext& c, Rng& rng, Explanation& ex)
{
    const auto rules = rulesFor (type);
    if (rules.minDuration > 0)
    {
        auto tooShort = [&]
        {
            return std::any_of (p.onsets.begin(), p.onsets.end(),
                                [&] (const Onset& o) { return o.duration < rules.minDuration; });
        };
        while (p.onsets.size() > 1 && tooShort())
            if (! thin (p, c, rng, ex))
                break;
    }
    if (rules.staccatoBeforeGap && p.onsets.size() >= 3)
    {
        // Breakdowns live from rests (S-GARZA2021): without one, the weakest inner attack becomes a rest (PRAXIS).
        bool gap = false;
        for (std::size_t i = 1; i < p.onsets.size(); ++i)
            gap = gap || p.onsets[i].onset > p.onsets[i - 1].onset + p.onsets[i - 1].duration;
        if (! gap)
        {
            auto weightOf = [&] (std::size_t i) { return weightAt (c.metric.bars, c.metric.grouping, c.metric.grid, p.onsets[i].onset); };
            std::size_t weakest = 1;
            for (std::size_t i = 2; i + 1 < p.onsets.size(); ++i)
                if (weightOf (i) < weightOf (weakest))
                    weakest = i;
            auto e = entry ("type.breakdown.rest", "PRAXIS");
            e.args["tick"] = std::to_string (p.onsets[weakest].onset);
            ex.push_back (std::move (e));
            p.onsets.erase (p.onsets.begin() + static_cast<std::ptrdiff_t> (weakest));
        }
    }
    if (rules.everyGridStep && c.metric.grid > 0)
    {
        Tick s = c.metric.grid;
        while (s < c.minIoi)
            s += c.metric.grid;
        // One run per bar so that no note crosses a bar line; a remainder shorter than s lengthens the last note.
        std::vector<std::pair<Tick, Tick>> spans;
        for (const auto& b : c.metric.bars)
            if (b.start < p.length)
                spans.push_back ({ b.start, std::min (p.length, b.start + b.sig.barTicks()) });
        if (spans.empty())
            spans.push_back ({ 0, p.length });
        p.onsets.clear();
        for (const auto& [from, to] : spans)
        {
            for (Tick t = from; t + s <= to; t += s)
                p.onsets.push_back ({ t, s, 0, {} });
            if (! p.onsets.empty() && p.onsets.back().onset >= from)
                p.onsets.back().duration = to - p.onsets.back().onset;
            else if (to - from > 0)
                p.onsets.push_back ({ from, to - from, 0, {} });
        }
        if (s > c.metric.grid)
        {
            auto e = entry ("type.tremolo.slowed", "PRAXIS");
            e.args["step"] = std::to_string (s);
            ex.push_back (std::move (e));
        }
    }
}

void applyAccents (PatternSpan& p, RiffType type, const SteerContext& c, const RhythmParams& rp, Rng& rng,
                   Explanation& ex)
{
    // (1) cell accents stay. (2) beat-level onsets by chance, in time order (PRAXIS).
    // Breakdowns stay mostly muted (S-WIKI-DEATHCORE): at most a quarter of their attacks is accented (PRAXIS).
    int added = 0;
    std::size_t room = type == RiffType::Breakdown ? p.onsets.size() / 4 : p.onsets.size();
    for (const auto& o : p.onsets)
        room -= (o.artic & Accent) != 0 && room > 0 ? 1 : 0;
    for (auto& o : p.onsets)
        if (weightAt (c.metric.bars, c.metric.grouping, c.metric.grid, o.onset) >= beatLevelWeight()
            && rng.chance (rp.accentPermille) && (o.artic & Accent) == 0 && room > 0)
        {
            --room;
            o.artic = static_cast<std::uint16_t> (o.artic | Accent);
            ++added;
        }
    // (3) weak-beat syncopation: accent every onset that adds to the LHL sum (S-GARZA2021, S-LHL).
    if (type == RiffType::WeakBeatSyncopation)
    {
        const auto per = lhlPerOnset (p, c.metric);
        for (std::size_t i = 0; i < p.onsets.size(); ++i)
            if (per[i] > 0 && (p.onsets[i].artic & Accent) == 0)
            {
                p.onsets[i].artic = static_cast<std::uint16_t> (p.onsets[i].artic | Accent);
                ++added;
            }
    }
    auto e = entry ("rhythm.accents", "PRAXIS");
    e.args["added"] = std::to_string (added);
    ex.push_back (std::move (e));
}

void applyArticulation (std::vector<Event>& events, std::span<const RiffType> typeOfSlot, const TechniqueParams& tp)
{
    // Palm-mute placement S-WIKI-THRASH, S-WIKI-DEATH; open types ring (S-GARZA2021).
    for (std::size_t i = 0; i < events.size(); ++i)
    {
        auto& e = events[i];
        const auto slot = static_cast<std::size_t> (std::max (0, e.slot));
        const RiffType type = slot < typeOfSlot.size() ? typeOfSlot[slot] : RiffType::PedalTone;
        const auto rules = rulesFor (type);
        auto set = [&] (std::uint16_t flag) { e.artic = static_cast<std::uint16_t> (e.artic | flag); };
        auto clear = [&] (std::uint16_t flag) { e.artic = static_cast<std::uint16_t> (e.artic & ~flag); };
        if (rules.open)
        {
            clear (PalmMute);
            set (LetRing);
        }
        else
        {
            const bool accent = (e.artic & Accent) != 0;
            bool pm = false;
            switch (tp.palmMute)
            {
                case PalmMuteRule::None: break;
                case PalmMuteRule::All: pm = true; break;
                case PalmMuteRule::AllButAccents: pm = ! accent; break;
                case PalmMuteRule::PedalOnly:
                    pm = e.role == Role::Pedal || (e.role == Role::Unassigned && ! accent);
                    break;
            }
            if (pm)
            {
                set (PalmMute);
                clear (LetRing);
            }
        }
        if (rules.staccatoBeforeGap && i + 1 < events.size() && events[i + 1].onset > e.onset + e.duration)
            set (Staccato);
    }
}
}
