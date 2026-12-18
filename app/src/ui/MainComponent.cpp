#include "ui/MainComponent.h"

#include "export/ProjectFiles.h"
#include "state/Startup.h"
#include "state/TabImport.h"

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
      topBar_ (session, engine, settings), params_ (session), tab_ (session, engine),
      info_ (session), bottom_ (session)
{
    setWantsKeyboardFocus (true);
    topBar_.onSelectPreset = [this] (const std::string& id) 
    {
        guardUnsaved ([this, id] { selectPreset (id); });
    };
    topBar_.onOpen = [this] { open(); };
    topBar_.onImport = [this] { importTab(); };
    topBar_.onSave = [this] { save(); };
    topBar_.onSaveAs = [this] { saveAs(); };
    topBar_.onAudioSettings = [this] { dialogs_->showAudioSettings (engine_, settings_, [safe = SafePointer<MainComponent> (this)] { if (safe != nullptr) safe->topBar_.refreshLevels(); }); };
    topBar_.onRegenerate = [this] { regenerate(); };
    topBar_.onMode = [this] (riff::Mode m)
    {
        if (m != session_.request().mode)
            guardEdits ([this, m] { session_.setMode (m); });
    };
    topBar_.onSeeds = [this] (std::uint64_t r, std::uint64_t p) { guardEdits ([this, r, p] { session_.setSeeds (r, p); }); };
    tab_.onShowIssues = [this] { showIssues(); };
    tab_.onRegenerateBar = [this] (int bar) { guardEdits ([this, bar] { session_.regenerateBar (bar); }); };
    info_.onShowBar = [this] (int bar) { tab_.showBar (bar); };
    bottom_.onVariation = [this] (riff::Op op, int slot) { guardEdits ([this, op, slot] { session_.applyVariation (op, slot); }); };
    bottom_.onExport = [this] (ExportKind kind) { exportAs (kind); };
    bottom_.onCopyTab = [this]
    {
        juce::SystemClipboard::copyTextToClipboard (asciiTabText (session_));
        showMessage (de ("Die Tabulatur liegt als Text in der Zwischenablage. Einfügen mit Strg+V."), false);
    };
    bottom_.midiDrag().onError = [this] (const juce::String& text) { showMessage (text, true); };
    params_.onReloadPresets = [this] { reloadPresets(); };
    addAndMakeVisible (topBar_);
    addAndMakeVisible (params_);
    addAndMakeVisible (tab_);
    addAndMakeVisible (info_);
    addAndMakeVisible (bottom_);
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
    if (! session_.selectPreset (id))
        return;
    settings_.lastPreset = juce::String::fromUTF8 (id.c_str());
    // A new riff without changes of its own; saving it must not replace the file of the old one.
    setProjectFile ({});
    session_.markSaved();
}

void MainComponent::regenerate()
{
    if (! session_.canRegenerate())
        return;
    if (! session_.importedRiff())
        return guardEdits ([this] { session_.regenerate(); });
    // An imported tab cannot be rebuilt from a recipe, so it is only dropped after a yes (undo brings it back).
    dialogs_->confirm (de ("Importierten Tab ersetzen?"), de ("Neu erzeugen ersetzt den importierten Tab durch ein neues Riff. Fortfahren?"),
                       "Ersetzen", [safe = SafePointer<MainComponent> (this)] (bool yes)
                       {
                           if (yes && safe != nullptr)
                               safe->session_.regenerate();
                       });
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

void MainComponent::guardUnsaved (std::function<void()> action)
{
    if (! session_.dirty())
        return action();
    if (std::exchange (asking_, true))
        return;
    dialogs_->askUnsaved ([safe = SafePointer<MainComponent> (this), action] (Dialogs::Unsaved answer)
                          {
                              if (safe == nullptr)
                                  return;
                              safe->asking_ = false;
                              if (answer == Dialogs::Unsaved::Save)
                                  safe->save (action);
                              else if (answer == Dialogs::Unsaved::Discard)
                                  action();
                          });
}

// --- files ---------------------------------------------------------------------

juce::File MainComponent::folder() const
{
    if (juce::File::isAbsolutePath (settings_.lastFolder))
        if (const juce::File f (settings_.lastFolder); f.isDirectory())
            return f;
    return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory);
}

void MainComponent::rememberFolder (const juce::File& f) { settings_.lastFolder = f.getParentDirectory().getFullPathName(); }

void MainComponent::setProjectFile (const juce::File& f)
{
    projectFile_ = f;
    refreshTitle();
}

void MainComponent::refreshTitle()
{
    // The project file names the window; without one an imported tab does.
    juce::String name;
    if (projectFile_ != juce::File())
        name = projectFile_.getFileNameWithoutExtension();
    else if (session_.importedRiff())
        name = juce::String::fromUTF8 (session_.importTitle().c_str());
    if (auto* window = findParentComponentOfClass<juce::DocumentWindow>())
        window->setName (name.isEmpty() ? juce::String ("Riff Forge") : name + de (" – Riff Forge"));
}

void MainComponent::chooseTarget (const juce::String& title, const juce::String& name, const juce::String& extension,
                                  std::function<void (juce::File)> done)
{
    dialogs_->chooseFileToSave (title, folder().getChildFile (name + extension), "*" + extension,
                                [safe = SafePointer<MainComponent> (this), extension, done] (juce::File chosen)
                                {
                                    if (safe == nullptr || chosen == juce::File())
                                        return;
                                    if (chosen.getFileName().endsWithIgnoreCase (extension))
                                        return done (chosen);
                                    const juce::File target (chosen.getFullPathName() + extension);
                                    if (! target.exists())
                                        return done (target);
                                    safe->dialogs_->confirm (de ("Datei ersetzen?"), de ("„") + target.getFileName() + de ("“ gibt es schon. Ersetzen?"),
                                                             "Ersetzen", [done, target] (bool yes) { if (yes) done (target); });
                                });
}

void MainComponent::writeProject (const juce::File& file, std::function<void()> then)
{
    juce::String error;
    if (! saveProjectTo (session_, file, error))
        return dialogs_->showError (de ("Speichern nicht möglich"), error);
    rememberFolder (file);
    setProjectFile (file);
    showMessage ("Gespeichert: " + file.getFileName(), false);
    if (then)
        then();
}

void MainComponent::save (std::function<void()> then)
{
    if (! session_.hasRiff())
        return;
    if (projectFile_ == juce::File())
        saveAs (std::move (then));
    else
        writeProject (projectFile_, std::move (then));
}

void MainComponent::saveAs (std::function<void()> then)
{
    if (! session_.hasRiff())
        return;
    chooseTarget ("Projekt speichern", projectFile_ == juce::File() ? exportName (session_) : projectFile_.getFileNameWithoutExtension(), kProjectExtension,
                  [safe = SafePointer<MainComponent> (this), then] (juce::File f) { if (safe != nullptr) safe->writeProject (f, then); });
}

void MainComponent::open()
{
    guardUnsaved ([this]
                  {
                      dialogs_->chooseFileToOpen (de ("Projekt öffnen"), folder(), juce::String ("*") + kProjectExtension,
                                                  [safe = SafePointer<MainComponent> (this)] (juce::File f)
                                                  {
                                                      if (safe == nullptr || f == juce::File())
                                                          return;
                                                      juce::String error;
                                                      if (! openProjectFrom (safe->session_, f, error))
                                                          return safe->dialogs_->showError (de ("Öffnen nicht möglich"), error);
                                                      safe->rememberFolder (f);
                                                      safe->setProjectFile (f);
                                                      if (safe->session_.notice().empty())
                                                          safe->showMessage (de ("Geöffnet: ") + f.getFileName(), false);
                                                  });
                  });
}

void MainComponent::importTab()
{
    if (session_.presetIds().empty())
        return;
    guardUnsaved ([this]
                  {
                      dialogs_->chooseFileToOpen (de ("Tab importieren"), folder(), "*.pdf;*" + juce::String (kRiffTextExtension),
                                                  [safe = SafePointer<MainComponent> (this)] (juce::File f)
                                                  {
                                                      if (safe == nullptr || f == juce::File())
                                                          return;
                                                      juce::String error;
                                                      if (! importTabFrom (safe->session_, f, error))
                                                          return safe->dialogs_->showError (de ("Import nicht möglich"), error);
                                                      safe->rememberFolder (f);
                                                      // A new riff without a file of its own, like after choosing a preset.
                                                      safe->setProjectFile ({});
                                                      if (! safe->session_.importIssues().empty())
                                                          safe->showIssues();
                                                  });
                  });
}

void MainComponent::showIssues()
{
    if (session_.importedRiff())
        dialogs_->showIssues (de ("Prüfliste: ") + juce::String::fromUTF8 (session_.importTitle().c_str()), session_.importIssues(),
                              [safe = SafePointer<MainComponent> (this)] (int bar) { if (safe != nullptr) safe->tab_.showBar (bar - 1); });
}

void MainComponent::exportAs (ExportKind kind)
{
    if (! session_.hasRiff())
        return;
    const auto title = kind == ExportKind::Midi ? "MIDI-Datei exportieren" : kind == ExportKind::MusicXml ? "MusicXML exportieren" : "ASCII-TAB exportieren";
    chooseTarget (title, exportName (session_), exportExtension (kind),
                  [safe = SafePointer<MainComponent> (this), kind] (juce::File f)
                  {
                      if (safe == nullptr)
                          return;
                      juce::String error;
                      if (! exportTo (safe->session_, kind, f, error))
                          return safe->dialogs_->showError (de ("Export nicht möglich"), error);
                      safe->rememberFolder (f);
                      safe->showMessage ("Exportiert: " + f.getFileName(), false);
                  });
}

void MainComponent::requestQuit (std::function<void()> quit) { guardUnsaved (std::move (quit)); }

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
    {
        feedSequencer();
        refreshTitle();
    }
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
    else if (ctrl ('s'))
        save();
    else if (key == juce::KeyPress ('s', juce::ModifierKeys::ctrlModifier | juce::ModifierKeys::shiftModifier, 0))
        saveAs();
    else if (ctrl ('o'))
        open();
    else if (ctrl ('i'))
        importTab();
    else if (ctrl ('e'))
        bottom_.showExportMenu();
    else
        return false;
    return true;
}

void MainComponent::paint (juce::Graphics& g)
{
    g.fillAll (Look::of (*this).panel);
}

void MainComponent::resized()
{
    auto a = mainAreas (getLocalBounds());
    topBar_.setBounds (a.top);
    params_.setBounds (a.left);
    tab_.setBounds (a.centre);
    info_.setBounds (a.right);
    hint_.setBounds (a.bottom.removeFromBottom (metrics::hintRow));
    bottom_.setBounds (a.bottom);
}
}
