#pragma once

#include "audio/AudioEngine.h"
#include "state/Session.h"
#include "support/FakeAudioDevice.h"
#include "ui/Dialogs.h"
#include "ui/Look.h"

#include <catch2/catch_test_macros.hpp>
#include <juce_gui_basics/juce_gui_basics.h>

#include <memory>

namespace uitest
{
/** Draws a component into an image. Opens no window. */
inline juce::Image snapshot (juce::Component& c, int width, int height)
{
    c.setSize (width, height);
    return c.createComponentSnapshot (c.getLocalBounds(), true, 1.0f, juce::SoftwareImageType {});
}

inline bool singleColour (const juce::Image& image)
{
    const auto first = image.getPixelAt (0, 0);
    for (int y = 0; y < image.getHeight(); y += 2)
        for (int x = 0; x < image.getWidth(); x += 2)
            if (image.getPixelAt (x, y) != first)
                return false;
    return true;
}

/** Writes build/screenshots/<name>.png. */
inline juce::File savePng (const juce::Image& image, const juce::String& name)
{
    const auto dir = juce::File (RIFF_BUILD_DIR).getChildFile ("screenshots");
    dir.createDirectory();
    const auto file = dir.getChildFile (name + ".png");
    file.deleteFile();
    juce::FileOutputStream out (file);
    REQUIRE (out.openedOk());
    REQUIRE (juce::PNGImageFormat().writeImageToStream (image, out));
    return file;
}

inline juce::Component* findId (juce::Component& root, const juce::String& id)
{
    for (auto* c : root.getChildren())
    {
        if (c->getComponentID() == id)
            return c;
        if (auto* found = findId (*c, id))
            return found;
    }
    return nullptr;
}

/** Component with the given id anywhere below root; fails the test if it is missing. */
template <class T>
T& get (juce::Component& root, const juce::String& id)
{
    INFO ("component " << id.toStdString());
    auto* c = dynamic_cast<T*> (findId (root, id));
    REQUIRE (c != nullptr);
    return *c;
}

/** What a click does, without waiting for the message loop. */
inline void click (juce::Button& b)
{
    REQUIRE (b.isEnabled());
    if (b.getClickingTogglesState())
        b.setToggleState (! b.getToggleState(), juce::sendNotificationSync);
    else
        b.onClick();
}

inline void type (juce::TextEditor& e, const juce::String& text)
{
    REQUIRE (e.isEnabled());
    e.setText (text, true);
    e.onReturnKey();
}

/** Answers every question at once and remembers it. */
struct FakeDialogs : riffapp::Dialogs
{
    bool answer = true;
    Unsaved unsaved = Unsaved::Cancel;
    juce::File file;                            // answer of both file dialogs
    juce::StringArray questions, errors;
    std::vector<riff::import::Issue> shownIssues;
    int issuesShown = 0;
    juce::File suggestion;
    int unsavedAsked = 0, audioShown = 0;

    void confirm (const juce::String&, const juce::String& text, const juce::String&, std::function<void (bool)> done) override
    {
        questions.add (text);
        done (answer);
    }
    void askUnsaved (std::function<void (Unsaved)> done) override
    {
        ++unsavedAsked;
        done (unsaved);
    }
    void showError (const juce::String&, const juce::String& text) override { errors.add (text); }
    void chooseFileToOpen (const juce::String&, const juce::File&, const juce::String&, std::function<void (juce::File)> done) override { done (file); }
    void chooseFileToSave (const juce::String&, const juce::File& s, const juce::String&, std::function<void (juce::File)> done) override
    {
        suggestion = s;
        done (file);
    }
    void showIssues (const juce::String&, const std::vector<riff::import::Issue>& issues, std::function<void (int)>) override
    {
        ++issuesShown;
        shownIssues = issues;
    }
    void showAudioSettings (riffapp::AudioEngine&, riffapp::AppSettings&, std::function<void()>) override { ++audioShown; }
    void showListeningTest (riffapp::hoertest::Context c) override
    {
        ++listeningShown;
        lastTest = std::move (c);
    }
    int listeningShown = 0;
    riffapp::hoertest::Context lastTest;
};

inline juce::MouseEvent mouseAt (juce::Component& c, juce::Point<float> p, int buttons = juce::ModifierKeys::leftButtonModifier)
{
    const auto now = juce::Time::getCurrentTime();
    return { juce::Desktop::getInstance().getMainMouseSource(), p, juce::ModifierKeys (buttons), juce::MouseInputSource::defaultPressure,
             juce::MouseInputSource::defaultOrientation, juce::MouseInputSource::defaultRotation, juce::MouseInputSource::defaultTiltX,
             juce::MouseInputSource::defaultTiltY, &c, &c, now, p, now, 1, false };
}

/** Session with the shipped presets and an engine that knows no real device. */
struct Rig
{
    explicit Rig (bool withDevice = true, const char* preset = "thrash")
        : session ([this] { return seed++; }), engine (std::make_unique<audiotest::FakeDeviceManager> (withDevice))
    {
        juce::LookAndFeel::setDefaultLookAndFeel (&look);
        message = engine.initialise ({});
        REQUIRE (session.loadPresets (RIFF_PRESETS_DIR).empty());
        if (preset != nullptr)
        {
            REQUIRE (session.selectPreset (preset));
            session.setSeeds (1, 1);
            session.markSaved();
        }
    }
    ~Rig() { juce::LookAndFeel::setDefaultLookAndFeel (nullptr); }

    juce::ScopedJuceInitialiser_GUI gui;
    riffapp::Look look;
    std::uint64_t seed = 100;
    riffapp::Session session;
    riffapp::AudioEngine engine;
    juce::String message;
};
}
