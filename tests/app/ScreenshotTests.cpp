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
