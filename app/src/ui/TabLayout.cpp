#include "ui/TabLayout.h"

#include "riffcore/Spelling.h"

#include <algorithm>
#include <cmath>

namespace riffapp
{
namespace
{
/** A bar before its place is known: the room after every glyph at scale 1. */
struct BarPlan
{
    riff::NotatedBar bar;
    bool showSig = false;
    std::vector<float> gaps;
    float fixed = 0;                // padding and time signature, does not scale
    float flexible = 0;             // sum of gaps
    float smallest = 0;
    float width (float scale) const { return fixed + flexible * scale; }
};

float roomFor (riff::Tick duration, float minGap)
{
    const float factor = 1.0f + 0.5f * std::log2 (std::max (1.0f, static_cast<float> (duration)) / static_cast<float> (riff::kSixteenth));
    return minGap * std::clamp (factor, 1.0f, 3.0f);
}

std::vector<BarPlan> planBars (const riff::Riff& riff, const TabMetrics& m)
{
    std::vector<BarPlan> plans;
    const riff::TimeSig* last = nullptr;
    auto notated = riff::spell (riff);
    for (std::size_t i = 0; i < notated.size(); ++i)
    {
        BarPlan p;
        p.bar = std::move (notated[i]);
        p.showSig = last == nullptr || ! (*last == riff.bars[i].sig);
        last = &riff.bars[i].sig;
        p.fixed = m.barPadding + (p.showSig ? m.sigWidth : 0.0f);
        for (const auto& g : p.bar.glyphs)
            p.gaps.push_back (roomFor (g.duration, m.minGlyphGap));
        for (const float g : p.gaps)
            p.flexible += g;
        // A nearly empty bar still needs room for its header.
        if (p.flexible > 0 && p.width (1) < m.minBarWidth)
        {
            const float up = (m.minBarWidth - p.fixed) / p.flexible;
            for (auto& g : p.gaps)
                g *= up;
            p.flexible *= up;
        }
        p.smallest = p.gaps.empty() ? m.minGlyphGap : *std::min_element (p.gaps.begin(), p.gaps.end());
        plans.push_back (std::move (p));
    }
    return plans;
}

float xAt (const TabSystem& s, riff::Tick t)
{
    const auto& a = s.anchors;
    const auto after = std::upper_bound (a.begin(), a.end(), t, [] (riff::Tick tick, const auto& p) { return tick < p.first; });
    if (after == a.begin())
        return a.front().second;
    if (after == a.end())
        return a.back().second;
    const auto& [t0, x0] = *(after - 1);
    const auto& [t1, x1] = *after;
    return x0 + (x1 - x0) * static_cast<float> (t - t0) / static_cast<float> (t1 - t0);
}

/** Like xAt, but a time on a bar line gives the line and not the first note behind it. */
float edgeAt (const TabSystem& s, std::span<const riff::Bar> bars, riff::Tick t)
{
    for (const auto& b : s.bars)
        if (bars[static_cast<std::size_t> (b.barIndex)].start == t)
            return b.bounds.getX();
    return t >= s.endTick ? s.bars.back().bounds.getRight() : xAt (s, t);
}

void addBeams (TabSystem& s, std::size_t from, const riff::NotatedBar& bar, int& nextGroup)
{
    // Eighth-based meters beam by quarters, otherwise no beam would ever appear.
    const riff::Tick beat = std::max<riff::Tick> (bar.sig.beatTicks(), riff::kPpq);
    const auto beatOf = [&] (std::size_t i) { return (bar.glyphs[i].onset - bar.start) / beat; };
    const auto beamable = [&] (std::size_t i) { return bar.glyphs[i].eventIndex >= 0 && bar.glyphs[i].type >= 8; };
    for (std::size_t i = 0; i < bar.glyphs.size();)
    {
        std::size_t end = i + 1;
        if (beamable (i))
            while (end < bar.glyphs.size() && beamable (end) && beatOf (end) == beatOf (i))
                ++end;
        if (end - i > 1)
        {
            for (std::size_t k = i; k < end; ++k)
                s.stems[from + k].beamGroup = nextGroup;
            ++nextGroup;
        }
        i = end;
    }
}

void addPalmMutes (TabSystem& s, std::size_t from)
{
    bool open = false;
    for (std::size_t i = from; i < s.stems.size(); ++i)
    {
        const auto& st = s.stems[i];
        if (st.rest || st.continued)
            continue;
        if ((st.artic & riff::PalmMute) == 0)
        {
            open = false;
            continue;
        }
        if (! open)
            s.palmMutes.push_back ({ st.x - 4, st.x + 4 });
        open = true;
        s.palmMutes.back().x1 = st.x + 4;
    }
}
}

TabLayoutResult layoutTab (const riff::Riff& riff, std::span<const riff::SlotPlan> slots, std::span<const riff::Tick> cycleStarts,
                           float width, const TabMetrics& m)
{
    TabLayoutResult result;
    const auto plans = planBars (riff, m);
    const int strings = std::max (1, riff.instrument.strings());
    const float available = width - m.leftMargin - 1;
    const float height = m.slotHeight + m.headerHeight + m.marksHeight + 2 * m.stringPadding
                         + static_cast<float> (strings - 1) * m.stringGap + m.rhythmHeight + (cycleStarts.empty() ? 0.0f : m.cycleHeight);
    float top = 0, lastScale = m.maxStretch;
    int group = 0;

    for (std::size_t from = 0; from < plans.size();)
    {
        std::size_t to = from + 1;
        float fixed = plans[from].fixed, flexible = plans[from].flexible;
        while (to < plans.size() && fixed + flexible + plans[to].width (1) <= available)
        {
            fixed += plans[to].fixed;
            flexible += plans[to].flexible;
            ++to;
        }
        // Riffs come in pairs of bars, so rows of 2 or 4 read better than 3 and a rest.
        if (to < plans.size() && to - from > 1 && (to - from) % 2 == 1)
        {
            --to;
            fixed -= plans[to].fixed;
            flexible -= plans[to].flexible;
        }
        float scale = flexible > 0 ? (available - fixed) / flexible : 1.0f;
        if (scale < 1.0f)                       // a single bar that is too wide
            scale = std::max (scale, std::min (1.0f, m.minGlyphGap * 0.6f / plans[from].smallest));
        else                                    // the last system is not stretched more than the one above
            scale = std::min (scale, to == plans.size() ? lastScale : m.maxStretch);
        lastScale = std::max (1.0f, scale);

        TabSystem s;
        s.startTick = plans[from].bar.start;
        const auto& lastBar = plans[to - 1].bar;
        s.endTick = lastBar.start + lastBar.sig.barTicks();
        const float headerY = top + m.slotHeight, marksY = headerY + m.headerHeight, stringsY = marksY + m.marksHeight + m.stringPadding;
        s.strokeY = marksY + 7;
        s.accentY = marksY + 19;
        s.palmMuteY = marksY + 32;
        for (int i = 0; i < strings; ++i)
            s.stringY.push_back (stringsY + static_cast<float> (i) * m.stringGap);
        s.rhythmY = s.stringY.back() + m.stringPadding;
        s.cycleY = s.rhythmY + m.rhythmHeight;

        float x = m.leftMargin;
        for (std::size_t b = from; b < to; ++b)
        {
            const auto& p = plans[b];
            const float w = p.width (scale);
            TabBar bar;
            bar.barIndex = static_cast<int> (b);
            bar.bounds = { x, headerY, w, s.rhythmY - headerY };
            bar.header = { x, headerY, w, m.headerHeight };
            bar.showSig = p.showSig;
            bar.sigText << p.bar.sig.num << "/" << p.bar.sig.den;
            s.bars.push_back (bar);

            const std::size_t firstStem = s.stems.size();
            float gx = x + p.fixed;
            for (std::size_t i = 0; i < p.bar.glyphs.size(); ++i)
            {
                const auto& g = p.bar.glyphs[i];
                const float room = p.gaps[i] * scale;
                s.anchors.emplace_back (g.onset, gx);
                TabStem st;
                st.x = gx;
                st.eventIndex = g.eventIndex;
                st.type = g.type;
                st.dots = g.dots;
                st.triplet = g.triplet;
                st.rest = g.eventIndex < 0;
                st.tieToNext = g.tieToNext;
                st.continued = g.tieFromPrev;
                if (! st.rest)
                {
                    const auto& e = riff.events[static_cast<std::size_t> (g.eventIndex)];
                    st.artic = e.artic;
                    st.stroke = e.stroke;
                    if (! st.continued)
                    {
                        // Numbers never get wider than the room between two columns.
                        const float before = i > 0 ? p.gaps[i - 1] * scale : room;
                        const auto add = [&] (int string, const juce::String& text)
                        {
                            const float fw = std::min ({ text.length() > 1 ? 15.0f : 9.0f, room - 0.5f, before - 0.5f });
                            const float y = s.stringY[static_cast<std::size_t> (std::clamp (strings - 1 - string, 0, strings - 1))];
                            s.frets.push_back ({ { gx - fw / 2, y - 6.5f, fw, 13 }, g.eventIndex, string, text });
                        };
                        if (e.notes.empty())
                            add (0, "x");
                        for (const auto& n : e.notes)
                            add (std::max (0, n.string), (e.artic & riff::Dead) != 0 ? "x" : n.fret < 0 ? "?" : juce::String (n.fret));
                    }
                }
                s.stems.push_back (st);
                gx += room;
            }
            addBeams (s, firstStem, p.bar, group);
            addPalmMutes (s, firstStem);
            x += w;
        }
        s.anchors.emplace_back (s.endTick, x);
        s.bounds = { 0, top, x, height };

        for (const auto& slot : slots)
        {
            const auto a = std::max (slot.start, s.startTick), z = std::min (slot.start + slot.length, s.endTick);
            if (a < z)
                s.slots.push_back ({ edgeAt (s, riff.bars, a), edgeAt (s, riff.bars, z),
                                     juce::String::charToString (static_cast<juce::juce_wchar> (slot.label)) + (slot.varied ? "'" : "") });
        }
        for (std::size_t i = 0; i < cycleStarts.size(); ++i)
            if (cycleStarts[i] >= s.startTick && cycleStarts[i] < s.endTick)
                s.cycleMarks.push_back ({ xAt (s, cycleStarts[i]), static_cast<int> (i) + 1 });

        result.totalHeight = s.bounds.getBottom();
        top = result.totalHeight + m.systemGap;
        result.systems.push_back (std::move (s));
        from = to;
    }
    return result;
}

std::optional<juce::Point<float>> playheadAt (const TabLayoutResult& l, riff::Tick t)
{
    for (const auto& s : l.systems)
        if (t >= s.startTick && t < s.endTick)
            return juce::Point<float> { xAt (s, t), s.bounds.getY() };
    return std::nullopt;
}

int eventAt (const TabLayoutResult& l, juce::Point<float> p)
{
    for (const auto& s : l.systems)
        if (s.bounds.contains (p))
            for (const auto& f : s.frets)
                if (f.bounds.contains (p))
                    return f.eventIndex;
    return -1;
}

int barHeaderAt (const TabLayoutResult& l, juce::Point<float> p)
{
    for (const auto& s : l.systems)
        for (const auto& b : s.bars)
            if (b.header.contains (p))
                return b.barIndex;
    return -1;
}
}
