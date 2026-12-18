#include "support/UiTestUtils.h"
#include "ui/MainComponent.h"

using namespace riffapp;
using namespace uitest;

namespace
{
void shoot (juce::Component& c, int w, int h, const juce::String& name)
{
    const auto image = snapshot (c, w, h);
    REQUIRE_FALSE (singleColour (image));
    REQUIRE (savePng (image, name).getSize() > 0);
}
}

TEST_CASE ("screenshots of the main window", "[app][screenshot]")
{
    Rig r;
    AppSettings settings;
    MainComponent main (r.session, r.engine, settings);
    shoot (main, 1280, 800, "main-1280x800");
    shoot (main, 1100, 700, "main-1100x700");
    shoot (main, 1920, 1080, "main-1920x1080");
}

TEST_CASE ("screenshot without an audio device", "[app][screenshot]")
{
    Rig r (false);
    AppSettings settings;
    MainComponent main (r.session, r.engine, settings);
    shoot (main, 1280, 800, "state-no-device");
}

TEST_CASE ("screenshot without a riff", "[app][screenshot]")
{
    Rig r (true, nullptr);
    AppSettings settings;
    MainComponent main (r.session, r.engine, settings);
    shoot (main, 1280, 800, "state-no-riff");
}

TEST_CASE ("screenshot of all parameters", "[app][screenshot]")
{
    Rig r;
    r.session.setParam ("pitch.pedalPermille", 345);
    ParamPanel panel (r.session);
    panel.setSize (272, 600);
    panel.expandAll (true);
    type (get<juce::TextEditor> (*panel.rowFor ("global.instrument.tuning"), "text"), "H2 X");
    // Five slices of the whole list side by side.
    juce::Image sheet (juce::Image::RGB, 272 * 5, 1300, true, juce::SoftwareImageType {});
    juce::Graphics g (sheet);
    const auto all = snapshot (panel, 272, 6500);
    for (int i = 0; i < 5; ++i)
        g.drawImageAt (all.getClippedImage ({ 0, i * 1300, 272, 1300 }), i * 272, 0);
    savePng (sheet, "params-all");
}

TEST_CASE ("screenshots of the states in the sketch", "[app][screenshot]")
{
    Rig r;
    AppSettings settings;
    MainComponent main (r.session, r.engine, settings, std::make_unique<FakeDialogs>());

    r.session.setMode (riff::Mode::RhythmOnly);
    shoot (main, 1280, 800, "state-rhythm-only");
    r.session.setMode (riff::Mode::Coupled);

    for (const char* preset : { "djent", "slam" })
    {
        REQUIRE (r.session.selectPreset (preset));
        r.session.setSeeds (1, 1);
        shoot (main, 1280, 800, juce::String ("preset-") + preset);
        shoot (main, 1100, 700, juce::String ("preset-") + preset + "-1100x700");
    }

    // Djent polymeter over 8 bars, also on a large screen.
    REQUIRE (r.session.selectPreset ("djent"));
    REQUIRE (r.session.setParams ({ { "global.riffBars", 8 } }));
    r.session.setSeeds (1, 1);
    shoot (main, 1280, 800, "preset-djent-8-bars");
    shoot (main, 1920, 1080, "preset-djent-8-bars-1920x1080");

    // Position shifts above the limit.
    REQUIRE (r.session.selectPreset ("thrash"));
    REQUIRE (r.session.setParams ({ { "playability.maxShiftsPerBar", 0 }, { "playability.level", "Custom" } }));
    bool found = false;
    for (std::uint64_t seed = 1; seed <= 60 && ! found; ++seed)
    {
        r.session.setSeeds (seed, seed);
        for (const auto& v : r.session.result().playability.violations)
            found = found || v.kind == riff::ViolationKind::ShiftsPerBar;
    }
    REQUIRE (found);
    shoot (main, 1280, 800, "state-warning");

    auto& tab = get<TabView> (main, "tabView");
    tab.selectEvent (3);
    REQUIRE (tab.keyPressed (juce::KeyPress ('m')));
    shoot (main, 1280, 800, "state-selection");
    shoot (main, 1100, 700, "state-selection-1100x700");

    auto file = r.session.toProject();
    file.engineVersion = 999;
    REQUIRE (r.session.loadProject (file).empty());
    shoot (main, 1280, 800, "state-old-file");
}

TEST_CASE ("screenshot of every technique sign", "[app][screenshot]")
{
    Rig r;
    auto file = r.session.toProject();
    file.engineVersion = 999;                   // shows the stored riff as it is
    auto riff = r.session.result().riff;
    const std::uint16_t signs[] = { riff::HammerOn, riff::PullOff, riff::Tap, riff::SlideIn, riff::Bend, riff::Pinch, riff::Dead, riff::Staccato };
    for (std::size_t i = 0; i < std::size (signs); ++i)
    {
        riff.events[i].artic = signs[i];
        if (i < 4)
            riff.events[i].stroke = riff::Stroke::None;
    }
    file.cachedRiff = riff;
    REQUIRE (r.session.loadProject (file).empty());
    TabView view (r.session, r.engine);
    shoot (view, 696, 400, "tab-techniques");
}

TEST_CASE ("screenshots of the metrics tab and the windows", "[app][screenshot]")
{
    Rig r;
    AppSettings settings;
    MainComponent main (r.session, r.engine, settings, std::make_unique<FakeDialogs>());
    click (get<juce::Button> (main, "tabMetrics"));
    shoot (main, 1280, 800, "main-metrics");
    shoot (main, 1100, 700, "main-metrics-1100x700");

    installGermanJuceTexts();
    const auto audio = makeAudioSettings (r.engine, settings, {});
    shoot (*audio, 560, 560, "dialog-audio");
    const auto box = makeMessageBox (de ("Ungespeicherte Änderungen"), "Das Riff ist noch nicht gespeichert. Vorher speichern?",
                                     { { "Speichern", 1 }, { "Nicht speichern", 2 }, { "Abbrechen", 0 } }, nullptr);
    REQUIRE_FALSE (box->isVisible());
    shoot (*box, box->getWidth(), box->getHeight(), "dialog-unsaved");
    juce::LocalisedStrings::setCurrentMappings (nullptr);
}
