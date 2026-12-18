#include "riffcore/Legacy.h"

#include <array>
#include <charconv>
#include <set>

namespace riff
{
namespace
{
constexpr std::array<std::string_view, 5> kTickPaths { "rhythm.grid", "rhythm.cellLength", "rhythm.swingUnit",
                                                       "rhythm.humanizeTicks", "pitch.holdTicks" };

void scale (Tick& t) { t *= kLegacyTickFactor; }

/** Scales a decimal integer in text; anything else stays as it is. */
void scaleText (std::string& s)
{
    long long v = 0;
    const auto* end = s.data() + s.size();
    const auto [ptr, ec] = std::from_chars (s.data(), end, v);
    if (ec == std::errc() && ptr == end)
        s = std::to_string (v * kLegacyTickFactor);
}

/** Which explanation arguments hold ticks; keys like "from" are ticks only for some rules. */
bool isTickArg (const ExplainEntry& e, const std::string& key)
{
    static const std::set<std::string> always { "tick", "ticks", "remainder", "minIoi" };
    if (always.count (key))
        return true;
    if (e.ruleId == "rhythm.gridAdjusted")
        return key == "from" || key == "to";
    if (e.ruleId == "type.tremolo.slowed")
        return key == "step";
    if (e.ruleId == "variation.displace")
        return key == "a";
    if (e.ruleId == "rhythm.op")
        return key == "a" && e.args.count ("op") && e.args.at ("op") == "displace";
    return false;
}
}

std::span<const std::string_view> tickParamPaths() { return kTickPaths; }

void scaleLegacyTicks (Params& p)
{
    scale (p.rhythm.grid);
    scale (p.rhythm.cellLength);
    scale (p.rhythm.swingUnit);
    p.rhythm.humanizeTicks *= kLegacyTickFactor;
    scale (p.pitch.holdTicks);
}

void scaleLegacyTicks (Riff& r)
{
    for (auto& b : r.bars)
        scale (b.start);
    for (auto& e : r.events)
    {
        scale (e.onset);
        scale (e.duration);
    }
    for (auto& d : r.drums)
        scale (d.onset);
    for (auto& e : r.explanation)
        for (auto& [key, value] : e.args)
            if (isTickArg (e, key))
                scaleText (value);
}

void scaleLegacyTicks (Recipe& r)
{
    scaleLegacyTicks (r.base.params);
    for (auto& step : r.steps)
        if (auto* v = std::get_if<VariationStep> (&step); v != nullptr && v->op.id == OpId::RhDisplace)
            v->op.a *= kLegacyTickFactor;
}

void scaleLegacyTicks (ProjectFile& f)
{
    scaleLegacyTicks (f.recipe);
    if (f.cachedRiff)
        scaleLegacyTicks (*f.cachedRiff);
}

void scaleLegacyPresetJson (Json& j)
{
    if (! j.is_object())
        return;
    if (auto params = j.find ("params"); params != j.end() && params->is_object())
        for (const auto path : kTickPaths)
            if (auto it = params->find (std::string (path)); it != params->end() && it->is_object())
                if (auto v = it->find ("value"); v != it->end() && v->is_number_integer())
                    *v = v->get<long long>() * kLegacyTickFactor;
    if (auto cells = j.find ("cells"); cells != j.end() && cells->is_array())
        for (auto& c : *cells)
            if (auto tokens = c.find ("tokens"); c.is_object() && tokens != c.end() && tokens->is_array())
                for (auto& t : *tokens)
                    if (t.is_string())
                    {
                        // "#n" raw ticks, also with prefixes or suffixes such as "r#600" or "#600>".
                        auto s = t.get<std::string>();
                        const auto hash = s.find ('#');
                        if (hash == std::string::npos)
                            continue;
                        auto end = hash + 1;
                        while (end < s.size() && s[end] >= '0' && s[end] <= '9')
                            ++end;
                        if (end == hash + 1)
                            continue;
                        auto digits = s.substr (hash + 1, end - hash - 1);
                        scaleText (digits);
                        t = s.substr (0, hash + 1) + digits + s.substr (end);
                    }
}
}
