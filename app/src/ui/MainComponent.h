#pragma once

#include "audio/AudioEngine.h"
#include "state/Session.h"
#include "state/Settings.h"
#include "ui/Dialogs.h"
#include "ui/HintLine.h"
#include "ui/ParamPanel.h"
#include "ui/TabView.h"
#include "ui/TopBar.h"

namespace riffapp
{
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
    void selectPreset (const std::string& id);
    void regenerate();
    void reloadPresets();

    Session& session_;
    AudioEngine& engine_;
    AppSettings& settings_;
    std::unique_ptr<Dialogs> dialogs_;
    TopBar topBar_;
    ParamPanel params_;
    TabView tab_;
    HintLine hint_;
    Hint message_;
    double playbackBpm_ = 0.0;
    bool hadDevice_ = false;
    juce::TooltipWindow tooltips_ { this, 600 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MainComponent)
};
}
