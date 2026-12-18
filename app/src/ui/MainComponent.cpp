#include "ui/MainComponent.h"

#include "state/Startup.h"

namespace riffapp
{
MainAreas mainAreas (juce::Rectangle<int> r)
{
    const bool narrow = r.getWidth() < 1280;
    MainAreas a;
    a.top = r.removeFromTop (2 * metrics::topRow);
    a.bottom = r.removeFromBottom (metrics::topRow + metrics::hintRow);
    a.left = r.removeFromLeft (narrow ? 248 : 272);
    a.right = r.removeFromRight (narrow ? 272 : 312);
    a.centre = r;
    return a;
}

MainComponent::MainComponent (Session& session, AudioEngine& engine, AppSettings& settings, std::unique_ptr<Dialogs> dialogs)
    : session_ (session), engine_ (engine), settings_ (settings), dialogs_ (dialogs != nullptr ? std::move (dialogs) : makeDialogs (*this)),
      topBar_ (session, engine, settings), params_ (session), tab_ (session, engine)
{
    setWantsKeyboardFocus (true);
    topBar_.onSelectPreset = [this] (const std::string& id) { selectPreset (id); };
    topBar_.onRegenerate = [this] { regenerate(); };
    topBar_.onMode = [this] (riff::Mode m)
    {
        if (m != session_.request().mode)
            guardEdits ([this, m] { session_.setMode (m); });
    };
    topBar_.onSeeds = [this] (std::uint64_t r, std::uint64_t p) { guardEdits ([this, r, p] { session_.setSeeds (r, p); }); };
    tab_.onRegenerateBar = [this] (int bar) { guardEdits ([this, bar] { session_.regenerateBar (bar); }); };
    params_.onReloadPresets = [this] { reloadPresets(); };
    addAndMakeVisible (topBar_);
    addAndMakeVisible (params_);
    addAndMakeVisible (tab_);
    addAndMakeVisible (hint_);
    session_.addListener (this);
    hadDevice_ = engine_.hasDevice();
    feedSequencer();
    refreshHint();
    startTimer (100);
}

MainComponent::~MainComponent() { session_.removeListener (this); }

void MainComponent::selectPreset (const std::string& id)
{
    if (session_.selectPreset (id))
        settings_.lastPreset = juce::String::fromUTF8 (id.c_str());
}

void MainComponent::regenerate()
{
    if (session_.canRegenerate())
        guardEdits ([this] { session_.regenerate(); });
}

void MainComponent::guardEdits (std::function<void()> action)
{
    const int n = session_.editsAtRisk();
    if (n == 0)
        return action();
    const auto text = (n == 1 ? de ("Dabei geht 1 Handänderung") : de ("Dabei gehen ") + juce::String (n) + de (" Handänderungen"))
                      + " verloren. Fortfahren?";
    dialogs_->confirm (de ("Handänderungen verwerfen?"), text, "Fortfahren",
                       [safe = SafePointer<MainComponent> (this), action] (bool yes)
                       {
                           if (yes && safe != nullptr)
                               action();
                       });
}

void MainComponent::reloadPresets()
{
    const auto text = loadErrorText (session_.loadPresets (toPath (presetsFolder())));
    showMessage (text.isEmpty() ? de ("Presets neu geladen.") : text, text.isNotEmpty());
}

void MainComponent::showMessage (const juce::String& text, bool warn)
{
    message_ = { text, warn };
    refreshHint();
}

void MainComponent::refreshHint()
{
    const bool device = engine_.hasDevice();
    hint_.show (message_.text.isNotEmpty() ? message_ : hintFor (session_, device), device, session_.dirty());
}

void MainComponent::feedSequencer()
{
    auto& seq = engine_.sequencer();
    seq.setPerformance (session_.playbackPerformance());
    if (session_.hasRiff())
    {
        playbackBpm_ = session_.result().riff.bpm;
        seq.setTempo (playbackBpm_);
    }
}

void MainComponent::sessionChanged (unsigned changes)
{
    if ((changes & Session::RiffChanged) != 0)
        feedSequencer();
    if ((changes & (Session::RiffChanged | Session::NoticeChanged)) != 0)
        message_ = {};
    topBar_.refresh();
    refreshHint();
}

void MainComponent::timerCallback()
{
    engine_.sequencer().collectGarbage();
    topBar_.refreshTransport();
    if (const bool device = engine_.hasDevice(); device != hadDevice_)
    {
        hadDevice_ = device;
        refreshHint();
    }
}

bool MainComponent::keyPressed (const juce::KeyPress& key)
{
    const auto ctrl = [&key] (char c) { return key == juce::KeyPress (c, juce::ModifierKeys::ctrlModifier, 0); };
    if (key == juce::KeyPress (juce::KeyPress::spaceKey))
        topBar_.togglePlay();
    else if (ctrl ('g'))
        regenerate();
    else if (ctrl ('z'))
        session_.undo();
    else if (ctrl ('y'))
        session_.redo();
    else
        return false;
    return true;
}

void MainComponent::paint (juce::Graphics& g)
{
    const auto& s = Look::of (*this);
    const auto a = mainAreas (getLocalBounds());
    g.fillAll (s.panel);
    g.setColour (s.line);
    g.fillRect (a.left.withLeft (a.left.getRight() - 1));
    g.fillRect (a.right.withWidth (1));
    g.fillRect (a.bottom.withHeight (1));
}

void MainComponent::resized()
{
    auto a = mainAreas (getLocalBounds());
    topBar_.setBounds (a.top);
    params_.setBounds (a.left);
    tab_.setBounds (a.centre);
    hint_.setBounds (a.bottom.removeFromBottom (metrics::hintRow));
}
}
