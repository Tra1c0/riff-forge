#pragma once

#include "audio/AudioEngine.h"
#include "state/Session.h"
#include "state/Settings.h"
#include "ui/BottomBar.h"
#include "ui/Dialogs.h"
#include "ui/HintLine.h"
#include "ui/InfoPanel.h"
#include "ui/ParamPanel.h"
#include "ui/StylePanel.h"
#include "ui/TabView.h"
#include "ui/TopBar.h"

namespace riffapp
{
/** Builds a riff from a style profile. Replaceable so that tests need no real generator. */
using StyleGenerator = std::function<riff::style::StyleResult (const riff::style::StyleProfile&, const riff::style::StyleRequest&)>;

struct MainAreas
{
    juce::Rectangle<int> top, left, centre, right, bottom;
};
/** Areas of the main window; the side panels get narrower below 1280 px. */
MainAreas mainAreas (juce::Rectangle<int>);

/** Content of the main window: places the areas, answers shortcuts, feeds the sequencer. */
class MainComponent : public juce::Component, private Session::Listener, private juce::Timer
{
public:
    /** The first three must outlive the component. Without dialogs the real windows are used. */
    MainComponent (Session&, AudioEngine&, AppSettings&, std::unique_ptr<Dialogs> = nullptr);
    ~MainComponent() override;

    /** A message that does not come from the session; stays until the session has something new to say. */
    void showMessage (const juce::String&, bool warn);
    juce::String hintText() const { return hint_.text(); }
    double playbackBpm() const { return playbackBpm_; }

    void save (std::function<void()> then = {});
    void saveAs (std::function<void()> then = {});
    void open();
    /** Asks for a PDF or .rifftext file and shows it; a fatal problem is an error dialog. */
    void importTab();
    /** Reads the style profile (profil.json). Missing or broken: a German message in the style area, no crash. */
    void loadProfile (const juce::File&);
    /** Asks for a profile file and loads it. */
    void chooseProfile();
    /** Builds a riff from the profile with the values of the style area and shows it like an imported tab. */
    void generateFromProfile();
    void setStyleGenerator (StyleGenerator);
    /** Opens the blind listening test with the profile and the genre, signature and distance of the style area. */
    void openListeningTest();
    /** Shows the check list of the imported tab. */
    void showIssues();
    void exportAs (ExportKind);
    /** Calls quit at once, after saving, or not at all if the user cancels. */
    void requestQuit (std::function<void()> quit);

    void paint (juce::Graphics&) override;
    void resized() override;
    bool keyPressed (const juce::KeyPress&) override;

private:
    void sessionChanged (unsigned) override;
    void timerCallback() override;
    void feedSequencer();
    void refreshHint();
    /** Runs the action at once, or after a yes if it would drop hand edits. */
    void guardEdits (std::function<void()> action);
    /** The same for unsaved changes, with the choice to save first. */
    void guardUnsaved (std::function<void()> action);
    void writeProject (const juce::File&, std::function<void()> then);
    /** Asks for a file, adds a missing extension and never replaces a file the dialog did not ask about. */
    void chooseTarget (const juce::String& title, const juce::String& name, const juce::String& extension, std::function<void (juce::File)>);
    juce::File folder() const;
    void rememberFolder (const juce::File&);
    void setProjectFile (const juce::File&);
    void refreshTitle();
    void selectPreset (const std::string& id);
    void regenerate();
    void reloadPresets();

    Session& session_;
    AudioEngine& engine_;
    AppSettings& settings_;
    std::unique_ptr<Dialogs> dialogs_;
    TopBar topBar_;
    ParamPanel params_;
    StylePanel style_;
    StyleGenerator styleGenerator_;
    TabView tab_;
    InfoPanel info_;
    BottomBar bottom_;
    HintLine hint_;
    Hint message_;
    juce::File projectFile_;                    // invalid until the project has a place
    bool asking_ = false;                       // the question about unsaved changes is open
    double playbackBpm_ = 0.0;
    bool hadDevice_ = false;
    juce::TooltipWindow tooltips_ { this, 600 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MainComponent)
};
}
