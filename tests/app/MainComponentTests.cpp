#include "support/UiTestUtils.h"
#include "ui/MainComponent.h"

using namespace riffapp;
using namespace uitest;

namespace
{
struct MainRig : Rig
{
    explicit MainRig (bool withDevice = true, const char* preset = "thrash") : Rig (withDevice, preset), main (session, engine, settings)
    {
        main.setSize (1280, 800);
    }
    AppSettings settings;
    MainComponent main;
};
}

TEST_CASE ("regenerate button creates a new riff", "[app][main]")
{
    MainRig r;
    const auto before = r.session.result().riff;
    click (get<juce::Button> (r.main, "regenerate"));
    REQUIRE_FALSE (riff::sameMusic (before, r.session.result().riff));
}

TEST_CASE ("mode buttons set the mode and show the active one", "[app][main]")
{
    MainRig r;
    REQUIRE (get<juce::Button> (r.main, "modeCoupled").getToggleState());
    click (get<juce::Button> (r.main, "modeRhythm"));
    REQUIRE (r.session.request().mode == riff::Mode::RhythmOnly);
    REQUIRE (get<juce::Button> (r.main, "modeRhythm").getToggleState());
    REQUIRE_FALSE (get<juce::Button> (r.main, "modeCoupled").getToggleState());
    REQUIRE_FALSE (get<juce::Button> (r.main, "lockPitch").isEnabled());
    REQUIRE (get<juce::Button> (r.main, "lockRhythm").isEnabled());
}

TEST_CASE ("tempo field sets parameter and accepts only valid numbers", "[app][main]")
{
    MainRig r;
    auto& bpm = get<juce::TextEditor> (r.main, "bpm");
    REQUIRE (bpm.getText() == "180");
    type (bpm, "200");
    REQUIRE (r.session.request().params.global.bpm == 200);
    REQUIRE (r.main.playbackBpm() == 200.0);
    type (bpm, "abc");
    REQUIRE (r.session.request().params.global.bpm == 200);
    type (bpm, "999");
    REQUIRE (r.session.request().params.global.bpm == 200);
}

TEST_CASE ("seed fields take whole numbers with return", "[app][main]")
{
    MainRig r;
    type (get<juce::TextEditor> (r.main, "seedRhythm"), "7");
    REQUIRE (r.session.request().seeds == riff::SeedSet { 7, 1 });
    type (get<juce::TextEditor> (r.main, "seedPitch"), "9");
    REQUIRE (r.session.request().seeds == riff::SeedSet { 7, 9 });
    type (get<juce::TextEditor> (r.main, "seedPitch"), "99999999999999999999999999");
    REQUIRE (r.session.request().seeds == riff::SeedSet { 7, 9 });
}

TEST_CASE ("locks rename and disable the regenerate button", "[app][main]")
{
    MainRig r;
    auto& regen = get<juce::Button> (r.main, "regenerate");
    REQUIRE (regen.getButtonText() == "Neu erzeugen");
    click (get<juce::Button> (r.main, "lockRhythm"));
    REQUIRE (regen.getButtonText() == juce::String::fromUTF8 ("Töne neu erzeugen"));
    REQUIRE (regen.isEnabled());
    click (get<juce::Button> (r.main, "lockPitch"));
    REQUIRE_FALSE (regen.isEnabled());
    click (get<juce::Button> (r.main, "lockRhythm"));
    REQUIRE (regen.getButtonText() == "Rhythmus neu erzeugen");
}

TEST_CASE ("transport follows the device", "[app][main]")
{
    SECTION ("without a device playback is off and the reason is shown")
    {
        MainRig r (false);
        for (const char* id : { "play", "rewind", "loop", "metronome", "masterVolume" })
            REQUIRE_FALSE (get<juce::Component> (r.main, id).isEnabled());
        REQUIRE (r.main.hintText().contains (juce::String::fromUTF8 ("Kein Audiogerät")));
        REQUIRE (get<juce::Button> (r.main, "regenerate").isEnabled());
    }
    SECTION ("with a device play starts and stops")
    {
        MainRig r;
        auto& play = get<juce::Button> (r.main, "play");
        click (play);
        REQUIRE (r.engine.sequencer().isPlaying());
        click (play);
        REQUIRE_FALSE (r.engine.sequencer().isPlaying());
        click (get<juce::Button> (r.main, "loop"));
        REQUIRE_FALSE (r.settings.loop);
        click (get<juce::Button> (r.main, "metronome"));
        REQUIRE (r.settings.metronome);
        get<juce::Slider> (r.main, "masterVolume").setValue (0.25, juce::sendNotificationSync);
        REQUIRE (r.settings.masterLevel == 0.25f);
    }
}

TEST_CASE ("choosing a preset loads it and is remembered", "[app][main]")
{
    MainRig r;
    auto& box = get<juce::ComboBox> (r.main, "preset");
    REQUIRE (box.getNumItems() == 3);
    for (int i = 0; i < box.getNumItems(); ++i)
        if (box.getItemText (i).containsIgnoreCase ("djent"))
            box.setSelectedItemIndex (i, juce::sendNotificationSync);
    REQUIRE (r.session.preset()->id == "djent");
    REQUIRE (r.settings.lastPreset == "djent");
}

TEST_CASE ("a right click does not press a button", "[app][main]")
{
    MainRig r;
    AppButton b ("b", "B", AppButton::Kind::Secondary);
    b.setSize (50, 28);
    b.mouseDown (mouseAt (b, { 10, 10 }, juce::ModifierKeys::rightButtonModifier));
    REQUIRE_FALSE (b.isDown());
}

TEST_CASE ("shortcuts work in the main window", "[app][main]")
{
    MainRig r;
    const auto before = r.session.result().riff;
    REQUIRE (r.main.keyPressed (juce::KeyPress ('g', juce::ModifierKeys::ctrlModifier, 0)));
    REQUIRE_FALSE (riff::sameMusic (before, r.session.result().riff));
    REQUIRE (r.main.keyPressed (juce::KeyPress ('z', juce::ModifierKeys::ctrlModifier, 0)));
    REQUIRE (riff::sameMusic (before, r.session.result().riff));
    REQUIRE (r.main.keyPressed (juce::KeyPress ('y', juce::ModifierKeys::ctrlModifier, 0)));
    REQUIRE_FALSE (riff::sameMusic (before, r.session.result().riff));
    REQUIRE (r.main.keyPressed (juce::KeyPress (juce::KeyPress::spaceKey)));
    REQUIRE (r.engine.sequencer().isPlaying());
    REQUIRE_FALSE (r.main.keyPressed (juce::KeyPress ('q')));
}

TEST_CASE ("no control leaves the window or covers a neighbour", "[app][main]")
{
    MainRig r;
    for (const auto [w, h] : { std::pair { 1280, 800 }, { 1100, 700 }, { 1920, 1080 } })
    {
        r.main.setSize (w, h);
        for (const char* bar : { "topBar" })
        {
            auto& parent = get<juce::Component> (r.main, bar);
            for (int i = 0; i < parent.getNumChildComponents(); ++i)
            {
                auto* a = parent.getChildComponent (i);
                if (! a->isVisible())
                    continue;
                INFO (w << " " << bar << " " << a->getComponentID().toStdString() << " " << a->getBounds().toString().toStdString());
                REQUIRE (parent.getLocalBounds().contains (a->getBounds()));
                REQUIRE_FALSE (a->getBounds().isEmpty());
                for (int k = i + 1; k < parent.getNumChildComponents(); ++k)
                    if (parent.getChildComponent (k)->isVisible())
                        REQUIRE_FALSE (a->getBounds().intersects (parent.getChildComponent (k)->getBounds()));
            }
        }
    }
}

TEST_CASE ("main area sizes follow the sketch", "[app][main]")
{
    const auto big = mainAreas ({ 0, 0, 1280, 800 });
    REQUIRE (big.top.getHeight() == 96);
    REQUIRE (big.bottom.getHeight() == 80);
    REQUIRE (big.left.getWidth() == 272);
    REQUIRE (big.right.getWidth() == 312);
    REQUIRE (big.centre.getWidth() == 696);
    const auto small = mainAreas ({ 0, 0, 1100, 700 });
    REQUIRE (small.left.getWidth() == 248);
    REQUIRE (small.right.getWidth() == 272);
    REQUIRE (small.centre.getWidth() == 580);
}
