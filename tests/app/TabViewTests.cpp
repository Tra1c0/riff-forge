#include "support/UiTestUtils.h"
#include "ui/MainComponent.h"

#include "riffcore/Recipe.h"

using namespace riffapp;
using namespace uitest;

namespace
{
struct TabRig : Rig
{
    explicit TabRig (const char* preset = "thrash") : Rig (true, preset), view (session, engine) { view.setSize (696, 624); }
    const std::vector<riff::Event>& events() const { return session.result().riff.events; }
    void key (int code) { REQUIRE (view.keyPressed (juce::KeyPress (code))); }
    TabView view;
};

std::vector<riff::Event> barOf (const riff::Riff& r, int bar)
{
    std::vector<riff::Event> out;
    const auto& b = r.bars[(size_t) bar];
    for (const auto& e : r.events)
        if (e.onset >= b.start && e.onset < b.start + b.sig.barTicks())
            out.push_back (e);
    return out;
}
}

TEST_CASE ("keys change the selected event", "[app][tabview]")
{
    TabRig r;
    r.view.selectEvent (3);
    REQUIRE (r.view.selectedEvent() == 3);

    const auto artic = r.events()[3].artic;
    r.key ('m');
    REQUIRE (r.events()[3].artic == (artic ^ riff::PalmMute));
    REQUIRE (r.view.selectedEvent() == 3);
    r.key ('a');
    REQUIRE (r.events()[3].artic == (artic ^ riff::PalmMute ^ riff::Accent));

    const int midi = r.events()[3].notes[0].midi;
    r.key (juce::KeyPress::upKey);
    REQUIRE (r.events()[3].notes[0].midi == midi + 1);
    r.key (juce::KeyPress::downKey);
    REQUIRE (r.events()[3].notes[0].midi == midi);

    const auto count = r.events().size();
    r.key (juce::KeyPress::deleteKey);
    REQUIRE (r.events().size() == count - 1);

    r.key (juce::KeyPress::leftKey);
    REQUIRE (r.view.selectedEvent() == 2);
    r.key (juce::KeyPress::rightKey);
    REQUIRE (r.view.selectedEvent() == 3);
}

TEST_CASE ("a click on a number selects its event, a click beside it nothing", "[app][tabview]")
{
    TabRig r;
    auto& canvas = get<juce::Component> (r.view, "tabCanvas");
    const auto& number = r.view.layout().systems[0].frets.back();
    canvas.mouseDown (mouseAt (canvas, number.bounds.getCentre().translated (12, 12)));
    REQUIRE (r.view.selectedEvent() == number.eventIndex);
    canvas.mouseDown (mouseAt (canvas, { 1, 1 }));
    REQUIRE (r.view.selectedEvent() == -1);
}

TEST_CASE ("without a selection edit keys do nothing", "[app][tabview]")
{
    TabRig r;
    const auto before = r.session.result().riff;
    REQUIRE_FALSE (r.view.keyPressed (juce::KeyPress ('m')));
    REQUIRE_FALSE (r.view.keyPressed (juce::KeyPress (juce::KeyPress::deleteKey)));
    REQUIRE (riff::sameMusic (before, r.session.result().riff));
    r.view.selectEvent (100000);
    REQUIRE (r.view.selectedEvent() == -1);
}

TEST_CASE ("a new riff clears the selection", "[app][tabview]")
{
    TabRig r;
    r.view.selectEvent (3);
    REQUIRE (r.view.selectionText().startsWith ("Auswahl: Takt 1, Schlag 2,5"));
    r.session.regenerate();
    REQUIRE (r.view.selectedEvent() == -1);
}

TEST_CASE ("bar button regenerates only its bar", "[app][tabview]")
{
    TabRig r;
    const auto before = r.session.result().riff;
    click (get<juce::Button> (r.view, "regenBar2"));
    const auto& after = r.session.result().riff;
    for (int bar = 0; bar < 4; ++bar)
    {
        INFO (bar);
        REQUIRE ((barOf (before, bar) == barOf (after, bar)) == (bar != 2));
    }
}

TEST_CASE ("bar buttons are off with polymeter and with both locks", "[app][tabview]")
{
    TabRig djent ("djent");
    auto& b = get<juce::Button> (djent.view, "regenBar0");
    REQUIRE_FALSE (b.isEnabled());
    REQUIRE (b.getTooltip().contains ("Polymeter"));
    djent.session.selectPreset ("thrash");
    REQUIRE (get<juce::Button> (djent.view, "regenBar0").isEnabled());
    djent.session.setLocks (true, true);
    REQUIRE_FALSE (get<juce::Button> (djent.view, "regenBar0").isEnabled());
}

TEST_CASE ("every fret number is readable", "[app][tabview]")
{
    for (const int width : { 580, 696 })
    {
        TabRig r;
        auto& canvas = get<juce::Component> (r.view, "tabCanvas");
        r.view.setSize (width, 624);
        const auto image = canvas.createComponentSnapshot (canvas.getLocalBounds(), true, 1.0f, juce::SoftwareImageType {});
        int numbers = 0;
        for (const auto& sys : r.view.layout().systems)
            for (const auto& f : sys.frets)
            {
                float lo = 1, hi = 0;
                const auto box = f.bounds.translated (12, 12).getSmallestIntegerContainer();
                for (int y = box.getY(); y < box.getBottom(); ++y)
                    for (int x = box.getX(); x < box.getRight(); ++x)
                    {
                        const float v = image.getPixelAt (x, y).getPerceivedBrightness();
                        lo = std::min (lo, v);
                        hi = std::max (hi, v);
                    }
                INFO (f.text.toStdString() << " at " << box.toString().toStdString());
                REQUIRE (lo < 0.2f);
                REQUIRE (hi > 0.6f);
                ++numbers;
            }
        REQUIRE (numbers > 20);
    }
}

TEST_CASE ("no riff shows a hint instead", "[app][tabview]")
{
    Rig r (true, nullptr);
    TabView view (r.session, r.engine);
    REQUIRE_FALSE (singleColour (snapshot (view, 696, 624)));
    REQUIRE_FALSE (view.keyPressed (juce::KeyPress (juce::KeyPress::rightKey)));
    view.showBar (2);
    view.updatePlayhead();
}

TEST_CASE ("playhead follows the sequencer and scrolls", "[app][tabview]")
{
    TabRig r;
    r.view.setSize (580, 320);
    auto& seq = r.engine.sequencer();
    r.engine.prepareBlock (48000.0, 480);
    seq.setPerformance (r.session.playbackPerformance());
    seq.setTempo (180);
    r.view.updatePlayhead();
    REQUIRE_FALSE (r.view.playhead().has_value());
    seq.play();
    std::vector<float> a (480), b (480);
    float* out[] = { a.data(), b.data() };
    float lastY = -1;
    for (int block = 0; block < 400; ++block)
    {
        r.engine.renderBlock (out, 2, 480);
        r.view.updatePlayhead();
        if (r.view.playhead())
        {
            REQUIRE (r.view.playhead()->y >= lastY);
            lastY = r.view.playhead()->y;
        }
    }
    REQUIRE (lastY > 0);                        // reached a later system
    auto& canvas = get<juce::Component> (r.view, "tabCanvas");
    REQUIRE (canvas.getY() < 0);
    seq.stop();
    r.engine.renderBlock (out, 2, 480);
    r.view.updatePlayhead();
    REQUIRE_FALSE (r.view.playhead().has_value());
}

TEST_CASE ("hand edits are only dropped after a question", "[app][main]")
{
    Rig r;
    AppSettings settings;
    auto owned = std::make_unique<FakeDialogs>();
    auto& dialogs = *owned;
    MainComponent main (r.session, r.engine, settings, std::move (owned));
    main.setSize (1280, 800);
    auto& tab = get<TabView> (main, "tabView");

    click (get<juce::Button> (main, "regenBar1"));
    REQUIRE (dialogs.questions.isEmpty());      // nothing to lose yet

    tab.selectEvent (0);
    REQUIRE (tab.keyPressed (juce::KeyPress ('a')));
    tab.selectEvent (1);
    REQUIRE (tab.keyPressed (juce::KeyPress ('a')));
    const auto edited = r.session.result().riff;

    dialogs.answer = false;
    click (get<juce::Button> (main, "regenerate"));
    click (get<juce::Button> (main, "regenBar1"));
    click (get<juce::Button> (main, "modeRhythm"));
    type (get<juce::TextEditor> (main, "seedPitch"), "55");
    REQUIRE (dialogs.questions.size() == 4);
    REQUIRE (dialogs.questions[0].contains (juce::String::fromUTF8 ("2 Handänderungen")));
    REQUIRE (riff::sameMusic (edited, r.session.result().riff));
    REQUIRE (get<juce::Button> (main, "modeCoupled").getToggleState());

    dialogs.answer = true;
    click (get<juce::Button> (main, "regenerate"));
    REQUIRE_FALSE (riff::sameMusic (edited, r.session.result().riff));
    REQUIRE (r.session.editsAtRisk() == 0);
}
