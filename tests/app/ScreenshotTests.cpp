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
