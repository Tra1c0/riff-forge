#include "support/UiTestUtils.h"
#include "ui/ParamPanel.h"

#include "riffcore/Playability.h"

using namespace riffapp;
using namespace uitest;

namespace
{
struct PanelRig : Rig
{
    PanelRig() : panel (session) { panel.setSize (272, 624); }
    template <class T> T& control (const char* path)
    {
        INFO (path);
        auto* c = dynamic_cast<T*> (panel.controlFor (path));
        REQUIRE (c != nullptr);
        return *c;
    }
    const riff::Params& params() const { return session.request().params; }
    ParamPanel panel;
};
}

TEST_CASE ("every parameter has a control", "[app][parampanel]")
{
    PanelRig r;
    for (const auto& d : paramTable())
    {
        INFO (d.path);
        REQUIRE (r.panel.controlFor (d.path) != nullptr);
    }
    REQUIRE (r.panel.controlFor ("global.nope") == nullptr);
}

TEST_CASE ("slider and number field set a value", "[app][parampanel]")
{
    PanelRig r;
    r.control<juce::Slider> ("pitch.pedalPermille").setValue (900, juce::sendNotificationSync);
    REQUIRE (r.params().pitch.pedalPermille == 900);
    auto& field = get<juce::TextEditor> (*r.panel.rowFor ("pitch.pedalPermille"), "number");
    REQUIRE (field.getText() == "90");
    type (field, "34,5");
    REQUIRE (r.params().pitch.pedalPermille == 345);
    type (field, "101");
    REQUIRE (r.params().pitch.pedalPermille == 345);
    REQUIRE (r.panel.rowFor ("pitch.pedalPermille")->errorText().isNotEmpty());
    type (field, "20");
    REQUIRE (r.panel.rowFor ("pitch.pedalPermille")->errorText().isEmpty());
}

TEST_CASE ("tuning takes note names and reports mistakes", "[app][parampanel]")
{
    PanelRig r;
    auto& tuning = r.control<juce::TextEditor> ("global.instrument.tuning");
    type (tuning, "D2 A2 D3 G3 B3 E4");
    REQUIRE (riff::tuningText (r.params().global.instrument) == "D2 A2 D3 G3 B3 E4");
    const auto before = r.params();
    for (const char* bad : { "H2 X", "", "E2 A2" })
    {
        type (tuning, bad);
        REQUIRE (r.params() == before);
        REQUIRE (r.panel.rowFor ("global.instrument.tuning")->errorText().isNotEmpty());
    }
    auto& strings = get<juce::ComboBox> (*r.panel.rowFor ("global.instrument.tuning"), "strings");
    strings.setSelectedItemIndex (2, juce::sendNotificationSync);
    REQUIRE (r.params().global.instrument.strings() == 8);
    REQUIRE (r.params().global.instrument.openMidi == riff::standardTuning (8).openMidi);
}

TEST_CASE ("lists and time signatures", "[app][parampanel]")
{
    PanelRig r;
    type (r.control<juce::TextEditor> ("global.barSigs"), "4/4, 7/8");
    REQUIRE (r.params().global.barSigs == std::vector<riff::TimeSig> { { 4, 4 }, { 7, 8 } });
    type (r.control<juce::TextEditor> ("global.barSigs"), "4/5");
    REQUIRE (r.params().global.barSigs.size() == 2);
    type (r.control<juce::TextEditor> ("pitch.rootPlan"), "0, 3 -2");
    REQUIRE (r.params().pitch.rootPlan == std::vector<int> { 0, 3, -2 });
    type (r.control<juce::TextEditor> ("pitch.rootPlan"), "0, drei");
    REQUIRE (r.params().pitch.rootPlan == std::vector<int> { 0, 3, -2 });
}

TEST_CASE ("special values have a switch", "[app][parampanel]")
{
    PanelRig r;
    for (const char* path : { "rhythm.densityPermille", "rhythm.syncopationTarget", "rhythm.cellLength", "pitch.rootMidi",
                              "pitch.positionFret", "pitch.pitchCycleLength" })
    {
        INFO (path);
        auto& row = *r.panel.rowFor (path);
        auto& automatic = get<juce::Button> (row, "automatic");
        auto& number = get<juce::TextEditor> (row, "number");
        if (! automatic.getToggleState())
            click (automatic);
        REQUIRE (automatic.getToggleState());
        REQUIRE_FALSE (number.isEnabled());
        click (automatic);
        REQUIRE_FALSE (automatic.getToggleState());
        REQUIRE (number.isEnabled());
        REQUIRE (number.getText().getIntValue() >= 0);      // 0 is the syncopation target of the thrash preset
        click (automatic);
        REQUIRE (automatic.getToggleState());
    }
    REQUIRE (r.params().rhythm.densityPermille == -1);
    REQUIRE (r.params().rhythm.cellLength == 0);
}

TEST_CASE ("skill level sets the limits and a limit sets the level to custom", "[app][parampanel]")
{
    PanelRig r;
    auto& level = r.control<juce::ComboBox> ("playability.level");
    level.setSelectedItemIndex (2, juce::sendNotificationSync);
    REQUIRE (r.params().playability == riff::playabilityDefaults (riff::SkillLevel::Advanced));
    REQUIRE (r.params().playability.maxSpan == 5);
    level.setSelectedItemIndex (0, juce::sendNotificationSync);
    REQUIRE (r.params().playability == riff::playabilityDefaults (riff::SkillLevel::Beginner));
    r.session.undo();                           // one step for all six values
    REQUIRE (r.params().playability == riff::playabilityDefaults (riff::SkillLevel::Advanced));
    r.control<juce::Slider> ("playability.maxSpan").setValue (4, juce::sendNotificationSync);
    REQUIRE (r.params().playability.maxSpan == 4);
    REQUIRE (r.params().playability.level == riff::SkillLevel::Custom);
    REQUIRE (level.getText() == "Eigene");
}

TEST_CASE ("fields follow the session", "[app][parampanel]")
{
    PanelRig r;
    r.session.selectPreset ("slam");
    const auto bpm = juce::String (r.session.preset()->defaults.global.bpm);
    REQUIRE (get<juce::TextEditor> (*r.panel.rowFor ("global.bpm"), "number").getText() == bpm);
    REQUIRE (bpm == "160");
}

TEST_CASE ("search shows only matching names", "[app][parampanel]")
{
    PanelRig r;
    auto& search = get<juce::TextEditor> (r.panel, "search");
    search.setText ("Pedal", true);
    search.onTextChange();
    int shown = 0;
    for (const auto& d : paramTable())
    {
        INFO (d.path);
        REQUIRE (r.panel.rowFor (d.path)->isVisible() == d.label.containsIgnoreCase ("Pedal"));
        shown += r.panel.rowFor (d.path)->isVisible() ? 1 : 0;
    }
    REQUIRE (shown >= 3);
}

TEST_CASE ("a changed value is marked and can be reset", "[app][parampanel]")
{
    PanelRig r;
    auto& row = *r.panel.rowFor ("pitch.pedalPermille");
    const int original = r.params().pitch.pedalPermille;
    REQUIRE (row.badgeText() == sourceBadge (*r.session.preset(), "pitch.pedalPermille"));
    r.control<juce::Slider> ("pitch.pedalPermille").setValue (120, juce::sendNotificationSync);
    REQUIRE (row.badgeText() == juce::String::fromUTF8 ("geändert"));
    click (get<juce::Button> (row, "reset"));
    REQUIRE (r.params().pitch.pedalPermille == original);
    REQUIRE (row.badgeText() != juce::String::fromUTF8 ("geändert"));
}

TEST_CASE ("operators and weights", "[app][parampanel]")
{
    PanelRig r;
    auto& ops = *r.panel.rowFor ("rhythm.allowedOps");
    const auto has = [&] { const auto& v = r.params().rhythm.allowedOps; return std::find (v.begin(), v.end(), riff::OpId::RhRotate) != v.end(); };
    const bool before = has();
    click (get<juce::Button> (ops, "RhRotate"));
    REQUIRE (has() != before);
    auto& weights = *r.panel.rowFor ("pitch.intervalWeights");
    type (get<juce::TextEditor> (weights, "weight6"), "250");
    REQUIRE (r.params().pitch.intervalWeights[6] == 250);
}

static void requireTidy (juce::Component& parent)
{
    for (int i = 0; i < parent.getNumChildComponents(); ++i)
    {
        auto* a = parent.getChildComponent (i);
        if (! a->isVisible())
            continue;
        INFO (a->getComponentID().toStdString() << " " << a->getBounds().toString().toStdString());
        REQUIRE (parent.getLocalBounds().contains (a->getBounds()));
        REQUIRE_FALSE (a->getBounds().isEmpty());
        for (int k = i + 1; k < parent.getNumChildComponents(); ++k)
            if (parent.getChildComponent (k)->isVisible())
                REQUIRE_FALSE (a->getBounds().intersects (parent.getChildComponent (k)->getBounds()));
    }
}

TEST_CASE ("no row overflows and nothing overlaps inside a row", "[app][parampanel]")
{
    PanelRig r;
    for (const char* preset : { "thrash", "slam", "djent" })
        for (const int width : { 248, 272 })
        {
            r.session.selectPreset (preset);
            r.panel.setSize (width, 600);
            r.panel.expandAll (true);
            for (const auto& d : paramTable())
            {
                INFO (preset << " " << d.path);
                auto& row = *r.panel.rowFor (d.path);
                requireTidy (row);
                requireTidy (get<juce::Component> (row, "editor"));
            }
        }
}

TEST_CASE ("old riffs cannot be changed", "[app][parampanel]")
{
    PanelRig r;
    auto file = r.session.toProject();
    file.engineVersion = 999;
    REQUIRE (r.session.loadProject (file).empty());
    REQUIRE (r.session.legacyRiff());
    REQUIRE_FALSE (r.control<juce::Slider> ("pitch.pedalPermille").isEnabled());
}

TEST_CASE ("lengths show as quarter notes and timing as milliseconds", "[app][parampanel]")
{
    const auto& cell = *findParam ("rhythm.cellLength");
    REQUIRE (shownNumber (cell, riff::kQuarter) == "1");
    REQUIRE (shownNumber (cell, riff::kWhole) == "4");
    REQUIRE (shownNumber (cell, riff::kEighth) == "0,5");
    REQUIRE (shownNumber (cell, riff::kQuarter + riff::kEighth) == "1,5");
    REQUIRE (parseNumber (cell, "1,5") == riff::kQuarter + riff::kEighth);
    REQUIRE (parseNumber (cell, "0.25") == riff::kSixteenth);
    REQUIRE (parseNumber (cell, "4") == riff::kWhole);
    REQUIRE_FALSE (parseNumber (cell, "100").has_value());          // above the maximum
    REQUIRE_FALSE (parseNumber (cell, "abc").has_value());
    const auto& hold = *findParam ("pitch.holdTicks");
    REQUIRE (parseNumber (hold, "0,25") == riff::kSixteenth);
    REQUIRE_FALSE (parseNumber (hold, "0,1").has_value());          // below the minimum of a sixteenth (1680 ticks)

    const auto& human = *findParam ("rhythm.humanizeTicks");
    REQUIRE (shownNumber (human, 168, 120) == "12,5");              // 168 ticks at 120 BPM
    REQUIRE (parseNumber (human, "12,5", 120) == 168);
    REQUIRE (parseNumber (human, "12,5", 240) == 336);
    REQUIRE_FALSE (parseNumber (human, "500", 120).has_value());
    REQUIRE (shownNumber (human, 0, 120) == "0");
}

TEST_CASE ("showing a length does not change the stored value", "[app][parampanel]")
{
    PanelRig r;
    REQUIRE (r.session.setParam ("pitch.holdTicks", riff::kQuarter + riff::kSixteenth));
    auto& field = get<juce::TextEditor> (*r.panel.rowFor ("pitch.holdTicks"), "number");
    REQUIRE (field.getText() == "1,25");
    field.grabKeyboardFocus();
    field.giveAwayKeyboardFocus();
    REQUIRE (r.params().pitch.holdTicks == riff::kQuarter + riff::kSixteenth);
}
