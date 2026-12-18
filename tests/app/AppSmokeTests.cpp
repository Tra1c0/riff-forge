#include "MainWindow.h"
#include "support/UiTestUtils.h"

TEST_CASE ("main window can be created and shown off-screen", "[app][smoke]")
{
    uitest::Rig r (false);
    riffapp::AppSettings settings;
    riffapp::MainWindow window ("Riff Forge", r.session, r.engine, settings, {});
    REQUIRE (window.getName() == "Riff Forge");
    REQUIRE (window.getWidth() >= 1100);
    REQUIRE (window.getHeight() >= 700);
    REQUIRE_FALSE (window.isVisible());
}
