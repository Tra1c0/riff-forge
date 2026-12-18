#include "support/UiTestUtils.h"
#include "ui/MainComponent.h"

#include <cmath>

using namespace riffapp;
using namespace uitest;

namespace
{
double channel (juce::uint8 c)
{
    const double v = c / 255.0;
    return v <= 0.03928 ? v / 12.92 : std::pow ((v + 0.055) / 1.055, 2.4);
}

double luminance (juce::Colour c) { return 0.2126 * channel (c.getRed()) + 0.7152 * channel (c.getGreen()) + 0.0722 * channel (c.getBlue()); }

/** WCAG contrast ratio; the foreground is laid over the background first if it is see-through. */
double contrast (juce::Colour fg, juce::Colour bg)
{
    fg = bg.overlaidWith (fg);
    const double a = luminance (fg), b = luminance (bg);
    return (std::max (a, b) + 0.05) / (std::min (a, b) + 0.05);
}

struct MainRig : Rig
{
    MainRig() : main (session, engine, settings) { main.setSize (1280, 800); }
    AppSettings settings;
    MainComponent main;
};
}

TEST_CASE ("text has at least 4.5 to 1 against every surface it is drawn on", "[app][look]")
{
    const Style s;
    const std::pair<const char*, juce::Colour> surfaces[] = { { "background", s.background }, { "panel", s.panel }, { "raised", s.raised } };
    const std::pair<const char*, juce::Colour> texts[] = { { "text", s.text }, { "textSecondary", s.textSecondary }, { "textMuted", s.textMuted },
                                                           { "accent", s.accent }, { "warn", s.warn } };
    for (const auto& [surfaceName, surface] : surfaces)
        for (const auto& [textName, text] : texts)
        {
            INFO (textName << " on " << surfaceName);
            REQUIRE (contrast (text, surface) >= 4.5);
        }
    SECTION ("text on the accent button")
    {
        REQUIRE (contrast (s.accentInk, s.accent) >= 4.5);
    }
    SECTION ("focus ring and borders against the surface (3 to 1 for shapes)")
    {
        REQUIRE (contrast (s.accent, s.background) >= 3.0);
        REQUIRE (contrast (s.accent, s.panel) >= 3.0);
    }
}

TEST_CASE ("every function of the top and bottom bar is reachable with the Tab key", "[app][look]")
{
    MainRig r;
    click (get<juce::Button> (r.main, "apply"));           // gives Undo something to undo
    auto traverser = r.main.createKeyboardFocusTraverser();
    REQUIRE (traverser != nullptr);
    std::vector<juce::String> order;
    for (auto* c : traverser->getAllComponents (&r.main))
        order.push_back (c->getComponentID());
    { juce::String all; for (auto& o : order) all << o << " "; WARN (all.toStdString()); }
    const auto at = [&] (const char* id)
    {
        INFO (id);
        const auto it = std::find (order.begin(), order.end(), juce::String (id));
        REQUIRE (it != order.end());
        return (int) (it - order.begin());
    };
    for (const char* id : { "preset", "modeRhythm", "modePitch", "modeCoupled", "seedRhythm", "seedPitch", "open", "save", "audio", "regenerate",
                            "lockRhythm", "lockPitch", "rewind", "play", "loop", "bpm", "metronome", "masterVolume", "operator", "operatorValue",
                            "slot", "apply", "undo", "export", "tabCanvas" })
        at (id);
    // Top bar first, then the work area, then the bottom bar; inside a row from left to right.
    REQUIRE (at ("preset") < at ("modeRhythm"));
    REQUIRE (at ("modeRhythm") < at ("seedRhythm"));
    REQUIRE (at ("seedPitch") < at ("open"));
    REQUIRE (at ("open") < at ("audio"));
    REQUIRE (at ("audio") < at ("regenerate"));
    REQUIRE (at ("regenerate") < at ("lockRhythm"));
    REQUIRE (at ("lockRhythm") < at ("play"));
    REQUIRE (at ("play") < at ("bpm"));
    REQUIRE (at ("masterVolume") < at ("operator"));
    REQUIRE (at ("tabCanvas") < at ("operator"));
    REQUIRE (at ("operator") < at ("apply"));
    REQUIRE (at ("apply") < at ("export"));
}

TEST_CASE ("painted lists and the tablature have a name and a text for screen readers", "[app][look]")
{
    MainRig r;
    for (const auto* id : { "tabCanvas" })
    {
        auto& c = *findId (r.main, id);
        REQUIRE (c.getTitle().isNotEmpty());
        REQUIRE (c.getDescription().contains ("Takt"));
        REQUIRE (c.isAccessible());
    }
    auto& info = *findId (r.main, "infoPanel");
    int named = 0;
    std::function<void (juce::Component&)> walk = [&] (juce::Component& c)
    {
        if ((c.getTitle() == de ("Erklärung") || c.getTitle() == "Messwerte") && c.getDescription().isNotEmpty())
            ++named;
        for (auto* k : c.getChildren())
            walk (*k);
    };
    walk (info);
    REQUIRE (named >= 2);
}
