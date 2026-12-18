#pragma once

#include "audio/AudioEngine.h"
#include "state/ListeningTest.h"
#include "state/Settings.h"
#include "riffimport/Songsterr.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>
#include <memory>

namespace riffapp
{
/** Every question to the user goes through here, so that tests can answer without a window. All calls return at once. */
class Dialogs
{
public:
    enum class Unsaved { Save, Discard, Cancel };
    virtual ~Dialogs() = default;

    virtual void confirm (const juce::String& title, const juce::String& text, const juce::String& okText, std::function<void (bool)>) = 0;
    virtual void askUnsaved (std::function<void (Unsaved)>) = 0;
    virtual void showError (const juce::String& title, const juce::String& text) = 0;
    /** Both give an invalid File if the user cancels. The save dialog asks before an existing file is replaced. */
    virtual void chooseFileToOpen (const juce::String& title, const juce::File& start, const juce::String& pattern,
                                   std::function<void (juce::File)>) = 0;
    virtual void chooseFileToSave (const juce::String& title, const juce::File& suggestion, const juce::String& pattern,
                                   std::function<void (juce::File)>) = 0;
    /** The check list of an imported tab, in a window that stays open beside the main window. A click on a line
        calls onShowBar with its bar (1-based, only for lines that name one). */
    virtual void showIssues (const juce::String& title, const std::vector<riff::import::Issue>&, std::function<void (int bar)> onShowBar) = 0;
    /** onChange after every moved control. */
    virtual void showAudioSettings (AudioEngine&, AppSettings&, std::function<void()> onChange) = 0;
    /** The blind listening test in its own window. */
    virtual void showListeningTest (hoertest::Context) = 0;
};

/** Real windows, centred on parent. */
std::unique_ptr<Dialogs> makeDialogs (juce::Component& parent);

struct DialogButton
{
    juce::String text;
    int result = 0;
};
/** Message box in the look of the app; the last button also answers to Escape, the first to Return. */
std::unique_ptr<juce::AlertWindow> makeMessageBox (const juce::String& title, const juce::String& text, const std::vector<DialogButton>&,
                                                   juce::Component* parent);

/** Content of the check list window: a summary line and one row per issue. */
std::unique_ptr<juce::Component> makeIssueList (const std::vector<riff::import::Issue>&, std::function<void (int bar)> onShowBar);

/** Content of the listening test window. */
std::unique_ptr<juce::Component> makeListeningTest (hoertest::Context);

/** Content of the audio window: device selection, four levels, guitar sound. */
std::unique_ptr<juce::Component> makeAudioSettings (AudioEngine&, AppSettings&, std::function<void()> onChange);
}
