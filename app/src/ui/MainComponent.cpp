#include "ui/MainComponent.h"

#include "export/ProjectFiles.h"
#include "state/Startup.h"
#include "state/TabImport.h"

#include "riffimport/ProfileIo.h"

#include <fstream>
#include <sstream>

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
      topBar_ (session, engine, settings), params_ (session), styleGenerator_ (riff::style::generateFromProfile), tab_ (session, engine),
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
    style_.onGenerate = [this] { generateFromProfile(); };
    style_.onChooseProfile = [this] { chooseProfile(); };
    style_.onListeningTest = [this] { openListeningTest(); };
    style_.onHeightChanged = [this] { resized(); };
    addAndMakeVisible (topBar_);
    addAndMakeVisible (params_);
    addAndMakeVisible (style_);
    addAndMakeVisible (tab_);
    addAndMakeVisible (info_);
    addAndMakeVisible (bottom_);
    addAndMakeVisible (hint_);
    loadProfile (profileFile (settings_));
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

void MainComponent::setStyleGenerator (StyleGenerator g)
{
    styleGenerator_ = g ? std::move (g) : StyleGenerator (riff::style::generateFromProfile);
}

void MainComponent::loadProfile (const juce::File& file)
{
    const auto missing = de ("Kein Stilprofil geladen – erst riffimport korpus und riffimport profil laufen lassen");
    std::ifstream in (toPath (file), std::ios::binary);
    if (! file.existsAsFile() || ! in)
        return style_.setProfile (std::nullopt, missing);
    std::ostringstream text;
    text << in.rdbuf();
    std::string error;
    auto profile = riff::style::profileFromJson (text.str(), error);
    if (! profile)
        return style_.setProfile (std::nullopt, de ("Das Stilprofil „") + file.getFileName() + de ("“ ist nicht lesbar: ") + juce::String::fromUTF8 (error.c_str()));
    int bands = 0;
    for (const auto& g : profile->genres)
        bands += (int) g.bands.size();
    if (bands == 0)
        return style_.setProfile (std::nullopt, de ("Das Stilprofil enthält keine Band. Erst riffimport korpus und riffimport profil laufen lassen."));
    const auto info = de ("Profil: ") + file.getFileName() + ", " + juce::String (bands) + (bands == 1 ? " Band." : " Bands.");
    style_.setProfile (std::move (profile), info);
}

void MainComponent::chooseProfile()
{
    const auto current = profileFile (settings_);
    dialogs_->chooseFileToOpen (de ("Stilprofil laden"), current.getParentDirectory().isDirectory() ? current.getParentDirectory() : folder(), "*.json",
                                [safe = SafePointer<MainComponent> (this)] (juce::File f)
                                {
                                    if (safe == nullptr || f == juce::File())
                                        return;
                                    safe->settings_.profilePath = f.getFullPathName();
                                    safe->loadProfile (f);
                                });
}

void MainComponent::generateFromProfile()
{
    const auto* profile = style_.profile();
    if (profile == nullptr)
        return showMessage (style_.statusText(), true);
    if (session_.presetIds().empty())
        return;
    // A style riff is replaced without a question (undo brings it back); anything else may hold unsaved work.
    const auto run = [this]
    {
        const auto* p = style_.profile();
        if (p == nullptr)
            return;
        auto request = style_.request();
        request.seed = session_.nextSeed();
        const auto result = styleGenerator_ (*p, request);
        if (! result.ok)
        {
            juce::String text;
            for (const auto& line : result.problems)
                text << (text.isEmpty() ? "" : "\n") << juce::String::fromUTF8 (line.c_str());
            if (text.isEmpty())
                text = de ("Es kam kein Riff heraus.");
            return dialogs_->showError (de ("Erzeugen aus dem Profil nicht möglich"), text);
        }
        if (! session_.importStyleRiff (result.best, request.band + " · Stil"))
            return dialogs_->showError (de ("Erzeugen aus dem Profil nicht möglich"), de ("Das Riff ist nicht brauchbar und wurde nicht übernommen."));
        setProjectFile ({});
    };
    if (session_.styleRiff())
        run();
    else
        guardUnsaved (run);
}

void MainComponent::openListeningTest()
{
    const auto* profile = style_.profile();
    if (profile == nullptr)
        return showMessage (style_.statusText(), true);
    const auto request = style_.request();
    hoertest::Context c;
    c.profile = *profile;       // a copy: the window may outlive a reload of the profile
    c.genre = request.genre;
    c.signature = request.signature;
    c.distance = request.distance;
    c.seed = session_.nextSeed();
    c.generator = styleGenerator_;
    c.resultsDir = hoertest::resultsDirFor (toPath (profileFile (settings_)));
    auto* sequencer = &engine_.sequencer();
    auto* settings = &settings_;
    c.player.play = [sequencer] (std::shared_ptr<const riff::Performance> performance, int bpm)
    {
        // Same synth and volume for every trial: fixed levels, no drums, no click, two passes.
        sequencer->stop();
        sequencer->setLevels (0.8f, 0.0f, 0.0f, 0.8f);
        sequencer->setGuitarSound ({});
        sequencer->setToneMode (ToneMode::Auto);   // same sound rules for real and generated riffs
        sequencer->setSpace (0.35f);
        sequencer->setLoop (false);
        sequencer->setMetronome (false);
        sequencer->setPerformance (std::move (performance));
        sequencer->setTempo (bpm);
        sequencer->play();
    };
    c.player.playing = [sequencer] { return sequencer->isPlaying(); };
    c.player.stop = [safe = SafePointer<MainComponent> (this), sequencer, settings]
    {
        // Gives the sequencer back to the main window.
        sequencer->stop();
        if (safe == nullptr)
            return;
        applySound (*settings, *sequencer);
        sequencer->setLoop (settings->loop);
        sequencer->setMetronome (settings->metronome);
        safe->feedSequencer();
    };
    dialogs_->showListeningTest (std::move (c));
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
    const int styleHeight = juce::jmin (style_.preferredHeight(), a.left.getHeight() / 2);
    style_.setBounds (a.left.removeFromBottom (styleHeight));
    params_.setBounds (a.left);
    tab_.setBounds (a.centre);
    info_.setBounds (a.right);
    hint_.setBounds (a.bottom.removeFromBottom (metrics::hintRow));
    bottom_.setBounds (a.bottom);
}
}
