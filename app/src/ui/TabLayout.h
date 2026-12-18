#pragma once

#include <optional>
#include <span>
#include <utility>
#include <vector>

#include <juce_graphics/juce_graphics.h>

#include "riffcore/Form.h"
#include "riffcore/Model.h"

namespace riffapp
{
/** Sizes in pixels. A system stacks from the top: slot names, bar headers, marks (stroke, accent, palm mute),
    strings, rhythm, and with polymeter a row for the cycle names. */
struct TabMetrics
{
    float stringGap = 14, minGlyphGap = 16, barPadding = 12, minBarWidth = 128, systemGap = 20;
    float slotHeight = 18, headerHeight = 26, marksHeight = 38, stringPadding = 8, rhythmHeight = 34, cycleHeight = 16;
    float leftMargin = 34, sigWidth = 24, maxStretch = 1.8f;
};

struct TabFret { juce::Rectangle<float> bounds; int eventIndex = 0; int string = 0; juce::String text; };
/** One written note or rest of the rhythm row. continued: a tied part, the attack stands further left. */
struct TabStem
{
    float x = 0;
    int eventIndex = -1;
    int type = 4;
    int dots = 0;
    bool triplet = false, rest = false, tieToNext = false, continued = false;
    std::uint16_t artic = 0;
    riff::Stroke stroke = riff::Stroke::None;
    int beamGroup = -1;
};
struct TabBar { juce::Rectangle<float> bounds, header; int barIndex = 0; juce::String sigText; bool showSig = false; };
struct TabSpan { float x0 = 0, x1 = 0; };                                // palm mute brackets
struct TabSlot { float x0 = 0, x1 = 0; juce::String label; };            // "A", "A'", "B"
struct TabMark { float x = 0; int number = 0; };                         // cycle starts, counted from 1

struct TabSystem
{
    juce::Rectangle<float> bounds;
    std::vector<float> stringY;                                          // highest string first
    std::vector<TabBar> bars;
    std::vector<TabFret> frets;
    std::vector<TabStem> stems;
    std::vector<TabSpan> palmMutes;
    std::vector<TabSlot> slots;
    std::vector<TabMark> cycleMarks;
    riff::Tick startTick = 0, endTick = 0;
    float strokeY = 0, accentY = 0, palmMuteY = 0, rhythmY = 0, cycleY = 0;     // rows: centres, rhythmY and cycleY the top
    std::vector<std::pair<riff::Tick, float>> anchors;                   // time to x, rising in both
};

struct TabLayoutResult
{
    std::vector<TabSystem> systems;
    float totalHeight = 0;
};

TabLayoutResult layoutTab (const riff::Riff&, std::span<const riff::SlotPlan>, std::span<const riff::Tick> cycleStarts,
                           float width, const TabMetrics& = {});
/** x of the time and top of its system; nothing outside the riff. */
std::optional<juce::Point<float>> playheadAt (const TabLayoutResult&, riff::Tick);
/** Event whose number is under the point, -1 if none. */
int eventAt (const TabLayoutResult&, juce::Point<float>);
/** Index of the bar whose header is under the point, -1 if none. */
int barHeaderAt (const TabLayoutResult&, juce::Point<float>);
}
