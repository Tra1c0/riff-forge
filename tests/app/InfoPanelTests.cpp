#include "support/UiTestUtils.h"
#include "ui/BottomBar.h"
#include "ui/InfoPanel.h"
#include "ui/MainComponent.h"
#include "ui/TopBar.h"

#include <catch2/catch_approx.hpp>

using namespace riffapp;
using namespace uitest;

namespace
{
int itemId (juce::ComboBox& box, const char* text)
{
    int id = 0;
    for (int i = 0; i < box.getNumItems(); ++i)
        if (box.getItemText (i) == juce::String::fromUTF8 (text))
            id = box.getItemId (i);
    INFO (text);
    REQUIRE (id > 0);
    return id;
}
}

TEST_CASE ("explanation lists every decision once", "[app][info]")
{
    Rig r;
    InfoPanel info (r.session);
    info.setSize (312, 600);
    const auto& all = r.session.result().riff.explanation;
    const auto rows = info.explanationRows();
    std::size_t total = 0;
    for (const auto& row : rows)
        total += (std::size_t) row.count;
    REQUIRE (total == all.size());
    REQUIRE (rows.size() < all.size());         // the four identical cell sentences are one entry
    for (const auto& row : rows)
    {
        REQUIRE (row.text.isNotEmpty());
        REQUIRE_FALSE (row.text.contains ("Quelle:"));
        REQUIRE (row.source.isNotEmpty());
        REQUIRE (row.sourceTip.length() >= row.source.length());
    }
    r.session.regenerate();
    std::size_t after = 0;
    for (const auto& row : info.explanationRows())
        after += (std::size_t) row.count;
    REQUIRE (after == r.session.result().riff.explanation.size());
}

TEST_CASE ("identical sentences in a row become one entry with count and bars", "[app][info]")
{
    const auto row = [] (const char* text, int bar)
    {
        ExplanationRow r;
        r.group = "Rhythmus";
        r.text = juce::String::fromUTF8 (text);
        r.source = "Praxis-Default";
        r.bar = bar;
        return r;
    };
    const auto merged = mergeRepeats ({ row ("Zelle A gewählt.", 0), row ("Zelle A gewählt.", 1), row ("Zelle A gewählt.", 2),
                                        row ("Zelle A gewählt.", 3), row ("Zelle B gewählt.", 0), row ("Zelle A gewählt.", 1) });
    REQUIRE (merged.size() == 3);
    REQUIRE (merged[0].count == 4);
    REQUIRE (merged[0].text == juce::String::fromUTF8 ("Zelle A gewählt (4-mal, Takt 1 bis 4)."));
    REQUIRE (merged[0].bar == 0);
    REQUIRE (merged[1].text == juce::String::fromUTF8 ("Zelle B gewählt."));
    REQUIRE (merged[2].count == 1);

    const auto same = mergeRepeats ({ row ("X.", 0), row ("X.", 0), row ("X.", 0) });
    REQUIRE (same.size() == 1);
    REQUIRE (same[0].text == "X (Takt 1, 3-mal).");

    const auto gaps = mergeRepeats ({ row ("X.", 0), row ("X.", 2) });
    REQUIRE (gaps[0].text == "X (2-mal, Takt 1, 3).");

    const auto noBar = mergeRepeats ({ row ("X.", -1), row ("X.", -1) });
    REQUIRE (noBar[0].text == "X (2-mal).");

    auto other = row ("X.", 0);
    other.group = juce::String::fromUTF8 ("Töne");
    REQUIRE (mergeRepeats ({ row ("X.", 0), other }).size() == 2);
}

TEST_CASE ("bar button in the explanation asks for that bar", "[app][info]")
{
    Rig r;
    InfoPanel info (r.session);
    info.setSize (312, 600);
    int shown = -1;
    info.onShowBar = [&] (int bar) { shown = bar; };
    int expected = -1;
    for (const auto& row : info.explanationRows())
        if (expected < 0 && row.bar >= 0)
            expected = row.bar;
    REQUIRE (expected >= 0);
    click (get<juce::Button> (info, "gotoBar" + juce::String (expected)));
    REQUIRE (shown == expected);
}

TEST_CASE ("metric table has six rows with a verdict in words", "[app][info]")
{
    Rig r;
    InfoPanel info (r.session);
    const auto rows = info.metricLines();
    REQUIRE (rows.size() == 6);
    const auto core = riff::metricRows (r.session.result().metrics, r.session.preset()->targets);
    for (std::size_t i = 0; i < rows.size(); ++i)
    {
        INFO (rows[i].name.toStdString());
        REQUIRE (rows[i].verdict == verdictText (core[i].verdict));
        REQUIRE (rows[i].help.isNotEmpty());
        REQUIRE (rows[i].value.fromLastOccurrenceOf (",", false, false).length() == 2);
    }
    REQUIRE (verdictText (riff::Verdict::Within) == "im Zielbereich");
    REQUIRE (verdictText (riff::Verdict::NoTarget) == "kein Ziel");
    REQUIRE (verdictText (riff::Verdict::Below) == "darunter");
    REQUIRE (verdictText (riff::Verdict::Above) == juce::String::fromUTF8 ("darüber"));
}

TEST_CASE ("info panel without a riff", "[app][info]")
{
    Rig r (true, nullptr);
    InfoPanel info (r.session);
    REQUIRE (info.explanationRows().empty());
    REQUIRE (info.metricLines().empty());
    REQUIRE_FALSE (singleColour (snapshot (info, 312, 600)));
    click (get<juce::Button> (info, "tabMetrics"));
    REQUIRE_FALSE (singleColour (snapshot (info, 312, 600)));
}

TEST_CASE ("pitch operators are off without pitches", "[app][info]")
{
    Rig r;
    BottomBar bar (r.session);
    auto& box = get<juce::ComboBox> (bar, "operator");
    REQUIRE (box.getNumItems() == 12);
    const int sequence = itemId (box, "Sequenz"), rotate = itemId (box, "Drehen");
    REQUIRE (box.isItemEnabled (sequence));
    box.setSelectedId (sequence, juce::sendNotificationSync);
    r.session.setMode (riff::Mode::RhythmOnly);
    REQUIRE_FALSE (box.isItemEnabled (sequence));
    REQUIRE_FALSE (box.isItemEnabled (itemId (box, "Krebs")));
    REQUIRE (box.isItemEnabled (rotate));
    REQUIRE (box.getSelectedId() != sequence);
}

TEST_CASE ("applying a variation and undo", "[app][info]")
{
    Rig r;
    // Equal eighths look the same when rotated, so take a riff with mixed lengths.
    for (std::uint64_t seed = 1; seed < 40; ++seed)
    {
        r.session.setSeeds (seed, seed);
        std::set<riff::Tick> lengths;
        for (const auto& e : r.session.result().riff.events)
            lengths.insert (e.duration);
        if (lengths.size() > 1)
            break;
    }
    BottomBar bar (r.session);
    const auto before = r.session.result().riff;
    auto& box = get<juce::ComboBox> (bar, "operator");
    box.setSelectedId (itemId (box, "Drehen"), juce::sendNotificationSync);
    get<juce::TextEditor> (bar, "operatorValue").setText ("1", true);    // return would apply at once
    click (get<juce::Button> (bar, "apply"));
    REQUIRE_FALSE (riff::sameMusic (before, r.session.result().riff));
    click (get<juce::Button> (bar, "undo"));
    REQUIRE (riff::sameMusic (before, r.session.result().riff));
    click (get<juce::Button> (bar, "redo"));
    REQUIRE_FALSE (riff::sameMusic (before, r.session.result().riff));
}

TEST_CASE ("value field only for operators that use it", "[app][info]")
{
    Rig r;
    BottomBar bar (r.session);
    auto& box = get<juce::ComboBox> (bar, "operator");
    auto& value = get<juce::TextEditor> (bar, "operatorValue");
    box.setSelectedId (itemId (box, "Krebs"), juce::sendNotificationSync);
    REQUIRE_FALSE (value.isEnabled());
    box.setSelectedId (itemId (box, "Verschieben"), juce::sendNotificationSync);
    REQUIRE (value.isEnabled());
    // One step is one grid step of the riff, not one tick.
    value.setText ("2", true);
    REQUIRE (bar.chosenOperator().a == 2 * r.session.request().params.rhythm.grid);
    value.setText ("abc", true);
    click (get<juce::Button> (bar, "apply"));
    REQUIRE ((bool) value.getProperties()["error"]);
}

TEST_CASE ("parts to choose from follow the riff", "[app][info]")
{
    Rig r;
    BottomBar bar (r.session);
    auto& box = get<juce::ComboBox> (bar, "slot");
    REQUIRE (box.getItemText (0) == "ganzes Riff");
    REQUIRE (box.getNumItems() == 1 + (int) r.session.result().layers.rhythm.slots.size());
    r.session.selectPreset ("djent");
    REQUIRE (box.getNumItems() == 1);           // polymeter: always the whole riff
}

TEST_CASE ("bottom bar controls stay inside and apart", "[app][info]")
{
    Rig r;
    AppSettings settings;
    MainComponent main (r.session, r.engine, settings, std::make_unique<FakeDialogs>());
    for (const auto [w, h] : { std::pair { 1280, 800 }, { 1100, 700 } })
    {
        main.setSize (w, h);
        auto& bar = get<juce::Component> (main, "bottomBar");
        for (int i = 0; i < bar.getNumChildComponents(); ++i)
        {
            auto* a = bar.getChildComponent (i);
            if (! a->isVisible())
                continue;
            INFO (w << " " << a->getComponentID().toStdString() << " " << a->getBounds().toString().toStdString());
            REQUIRE (bar.getLocalBounds().contains (a->getBounds()));
            for (int k = i + 1; k < bar.getNumChildComponents(); ++k)
                if (bar.getChildComponent (k)->isVisible())
                    REQUIRE_FALSE (a->getBounds().intersects (bar.getChildComponent (k)->getBounds()));
        }
    }
}

TEST_CASE ("old riffs allow no variation", "[app][info]")
{
    Rig r;
    auto file = r.session.toProject();
    file.engineVersion = 999;
    REQUIRE (r.session.loadProject (file).empty());
    BottomBar bar (r.session);
    REQUIRE_FALSE (get<juce::Button> (bar, "apply").isEnabled());
    REQUIRE (get<juce::Button> (bar, "export").isEnabled());
}

TEST_CASE ("audio settings change the stored levels", "[app][info]")
{
    Rig r;
    AppSettings settings;
    int changes = 0;
    const auto panel = makeAudioSettings (r.engine, settings, [&] { ++changes; });
    get<juce::Slider> (*panel, "drumLevel").setValue (1.0, juce::sendNotificationSync);
    get<juce::Slider> (*panel, "guitarLevel").setValue (0.5, juce::sendNotificationSync);
    get<juce::Slider> (*panel, "clickLevel").setValue (0.25, juce::sendNotificationSync);
    get<juce::Slider> (*panel, "masterLevel").setValue (0.75, juce::sendNotificationSync);
    REQUIRE (settings.drumLevel == 1.0f);
    REQUIRE (settings.guitarLevel == 0.5f);
    REQUIRE (settings.clickLevel == 0.25f);
    REQUIRE (settings.masterLevel == 0.75f);
    REQUIRE (changes == 4);
}

TEST_CASE ("audio settings choose the guitar voice and the space", "[app][info]")
{
    Rig r;
    AppSettings settings;
    int changes = 0;
    const auto panel = makeAudioSettings (r.engine, settings, [&] { ++changes; });
    auto& mode = get<juce::ComboBox> (*panel, "toneMode");
    REQUIRE (mode.getNumItems() == 3);
    REQUIRE (mode.getSelectedItemIndex() == 0);
    mode.setSelectedItemIndex (2, juce::sendNotificationSync);
    REQUIRE (settings.toneMode == 2);
    REQUIRE (r.engine.sequencer().cleanTone());
    REQUIRE (get<TextLabel> (*panel, "toneAuto").text().isEmpty());
    mode.setSelectedItemIndex (1, juce::sendNotificationSync);
    REQUIRE (settings.toneMode == 1);
    REQUIRE_FALSE (r.engine.sequencer().cleanTone());
    get<juce::Slider> (*panel, "space").setValue (0.9, juce::sendNotificationSync);
    REQUIRE (settings.space == Catch::Approx (0.9f));
    REQUIRE (changes == 3);

    mode.setSelectedItemIndex (0, juce::sendNotificationSync);
    const auto text = get<TextLabel> (*panel, "toneAuto").text();
    REQUIRE (text.startsWith ("Automatisch"));
    REQUIRE ((text.endsWith ("clean") || text.endsWith ("verzerrt")));

    AppSettings s;
    s.toneMode = 2;
    s.space = 0.1f;
    applySound (s, r.engine.sequencer());
    REQUIRE (r.engine.sequencer().cleanTone());
}
