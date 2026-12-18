#include "ui/TopBar.h"

#include <algorithm>
#include <charconv>

namespace riffapp
{
using Kind = AppButton::Kind;

void applySound (const AppSettings& s, Sequencer& seq)
{
    seq.setLevels (s.guitarLevel, s.drumLevel, s.clickLevel, s.masterLevel);
    GuitarSound sound;
    sound.drive = s.drive;
    sound.tone = s.tone;
    seq.setGuitarSound (sound);
    seq.setToneMode (static_cast<ToneMode> (juce::jlimit (0, 2, s.toneMode)));
    seq.setSpace (s.space);
}

TopBar::TopBar (Session& session, AudioEngine& engine, AppSettings& settings)
    : session_ (session), engine_ (engine), settings_ (settings),
      presetLabel_ ("Preset"), modeLabel_ ("Modus"), seedRhythmLabel_ ("Seed Rhythmus"), seedPitchLabel_ (de ("Seed Töne")), bpmLabel_ ("BPM"),
      modeRhythm_ ("modeRhythm", "Rhythmus", Kind::Segment), modePitch_ ("modePitch", de ("Töne"), Kind::Segment),
      modeCoupled_ ("modeCoupled", "Gekoppelt", Kind::Segment),
      seedRhythm_ ("seedRhythm", false), seedPitch_ ("seedPitch", false), bpm_ ("bpm"),
      open_ ("open", de ("Öffnen"), Kind::Ghost, Icon::Open), import_ ("import", de ("Tab importieren"), Kind::Ghost, Icon::Import),
      save_ ("save", "Speichern", Kind::Ghost, Icon::Save),
      audio_ ("audio", "Audio", Kind::Ghost, Icon::Sliders),
      regenerate_ ("regenerate", "Neu erzeugen", Kind::Primary),
      lockRhythm_ ("lockRhythm", "Rhythmus sperren", Kind::Toggle, Icon::LockOpen),
      lockPitch_ ("lockPitch", de ("Töne sperren"), Kind::Toggle, Icon::LockOpen),
      rewind_ ("rewind", {}, Kind::Ghost, Icon::Rewind), play_ ("play", {}, Kind::Secondary, Icon::Play),
      loop_ ("loop", "Loop", Kind::Toggle, Icon::Loop), metronome_ ("metronome", "Metronom", Kind::Toggle, Icon::Metronome),
      volume_ ("masterVolume")
{
    setComponentID ("topBar");
    preset_.setComponentID ("preset");
    preset_.setTitle ("Preset");
    preset_.setTooltip (de ("Das Genre: eine Datei mit Startwerten für alle Parameter. Die Wahl erzeugt sofort ein neues Riff."));
    preset_.setTextWhenNothingSelected ("Kein Preset");
    preset_.onChange = [this]
    {
        const int i = preset_.getSelectedItemIndex();
        if (i >= 0 && i < (int) presetIds_.size() && onSelectPreset)
            onSelectPreset (presetIds_[(size_t) i]);
        refresh();                              // the owner may have kept the old preset
    };

    modeRhythm_.setTooltip (de ("Erzeugt nur das Anschlagsmuster, ohne Tonhöhen."));
    modePitch_.setTooltip (de ("Erzeugt nur die Tonfolge auf gleichmäßigem Raster."));
    modeCoupled_.setTooltip (de ("Erzeugt Rhythmus und Töne passend zueinander."));
    const auto modeButton = [this] (AppButton& b, riff::Mode m)
    {
        b.onClick = [this, m]
        {
            if (onMode)
                onMode (m);
            refresh();
        };
    };
    modeButton (modeRhythm_, riff::Mode::RhythmOnly);
    modeButton (modePitch_, riff::Mode::PitchOnly);
    modeButton (modeCoupled_, riff::Mode::Coupled);

    for (auto* f : { &seedRhythm_, &seedPitch_ })
    {
        f->setTooltip (de ("Startwert des Zufalls: gleicher Seed und gleiche Parameter ergeben immer dasselbe Riff. Eingabe mit Enter."));
        f->setInputRestrictions (20, "0123456789");
        f->onCommit = [this] { commitSeeds(); };
    }
    seedRhythm_.setTitle ("Seed Rhythmus");
    seedPitch_.setTitle (de ("Seed Töne"));

    const auto calls = [] (std::function<void()>& f) { return [&f] { if (f) f(); }; };
    open_.setTitle (de ("Öffnen"));
    save_.setTitle ("Speichern");
    audio_.setTitle ("Audio");
    open_.setTooltip (de ("Gespeichertes Projekt öffnen (Strg+O)"));
    open_.onClick = calls (onOpen);
    import_.setTitle (de ("Tab importieren"));
    import_.setTooltip (de ("Tabulatur aus einem Songsterr-PDF oder einer .rifftext-Datei laden (Strg+I)"));
    import_.onClick = calls (onImport);
    save_.setTooltip (de ("Projekt speichern (Strg+S). Unter neuem Namen: Rechtsklick oder Strg+Umschalt+S."));
    save_.onClick = calls (onSave);
    save_.addMouseListener (this, false);
    audio_.setTooltip (de ("Ausgabegerät, Lautstärken und Gitarrenklang einstellen"));
    audio_.onClick = calls (onAudioSettings);
    regenerate_.onClick = calls (onRegenerate);

    for (auto* b : { &lockRhythm_, &lockPitch_ })
        b->onClick = [this]
        {
            session_.setLocks (lockRhythm_.getToggleState(), lockPitch_.getToggleState());
            refresh();
        };

    rewind_.setTitle ("Zum Anfang");
    rewind_.setTooltip ("Zum Anfang");
    rewind_.onClick = [this]
    {
        auto& seq = engine_.sequencer();
        const bool again = seq.isPlaying();
        seq.stop();
        if (again)
            seq.play();
        refreshTransport();
    };
    play_.onClick = [this] { togglePlay(); };
    loop_.setTooltip (de ("Wiederholt das Riff ohne Pause."));
    loop_.setToggleState (settings_.loop, juce::dontSendNotification);
    loop_.onClick = [this]
    {
        settings_.loop = loop_.getToggleState();
        engine_.sequencer().setLoop (settings_.loop);
    };
    metronome_.setTooltip (de ("Spielt auf jedem Schlag einen Klick dazu."));
    metronome_.setToggleState (settings_.metronome, juce::dontSendNotification);
    metronome_.onClick = [this]
    {
        settings_.metronome = metronome_.getToggleState();
        engine_.sequencer().setMetronome (settings_.metronome);
    };
    bpm_.setTitle ("Tempo");
    bpm_.setTooltip (de ("Tempo in Schlägen pro Minute (30 bis 400)"));
    bpm_.setInputRestrictions (3, "0123456789");
    bpm_.onCommit = [this] { commitBpm(); };
    volume_.setTitle (de ("Gesamtlautstärke"));
    volume_.setTooltip (de ("Gesamtlautstärke. Gitarre, Drums und Metronom einzeln: Knopf „Audio“."));
    volume_.setRange (0.0, 1.0, 0.01);
    volume_.onPreview = [this]
    {
        settings_.masterLevel = (float) volume_.getValue();
        applySound (settings_, engine_.sequencer());
    };

    for (auto* c : std::initializer_list<juce::Component*> {
             &presetLabel_, &preset_, &modeLabel_, &modeRhythm_, &modePitch_, &modeCoupled_, &seedRhythmLabel_, &seedRhythm_,
             &seedPitchLabel_, &seedPitch_, &open_, &import_, &save_, &audio_, &regenerate_, &lockRhythm_, &lockPitch_, &rewind_, &play_,
             &loop_, &bpmLabel_, &bpm_, &metronome_, &volume_ })
        addAndMakeVisible (c);
    // Tab walks the rows from left to right. Without this JUCE sorts by the top edge, and the shorter
    // segment buttons would come after the fields next to them.
    int order = 0;
    for (auto* c : std::initializer_list<juce::Component*> {
             &preset_, &modeRhythm_, &modePitch_, &modeCoupled_, &seedRhythm_, &seedPitch_, &open_, &import_, &save_, &audio_, &regenerate_,
             &lockRhythm_, &lockPitch_, &rewind_, &play_, &loop_, &bpm_, &metronome_, &volume_ })
        c->setExplicitFocusOrder (++order);

    auto& seq = engine_.sequencer();
    applySound (settings_, seq);
    seq.setLoop (settings_.loop);
    seq.setMetronome (settings_.metronome);
    refreshLevels();
    refresh();
}

void TopBar::mouseDown (const juce::MouseEvent& e)
{
    if (e.eventComponent != &save_ || ! e.mods.isPopupMenu() || ! save_.isEnabled())
        return;
    juce::PopupMenu menu;
    menu.addItem (de ("Speichern unter ..."), [safe = SafePointer<TopBar> (this)] { if (safe != nullptr && safe->onSaveAs) safe->onSaveAs(); });
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (save_));
}

void TopBar::commitSeeds()
{
    const auto parse = [] (Field& f) -> std::optional<std::uint64_t>
    {
        const auto t = f.getText().trim().toStdString();
        std::uint64_t v = 0;
        const auto [end, error] = std::from_chars (t.data(), t.data() + t.size(), v);
        const bool ok = ! t.empty() && error == std::errc {} && end == t.data() + t.size();
        f.setError (! ok);
        return ok ? std::optional<std::uint64_t> (v) : std::nullopt;
    };
    const auto r = parse (seedRhythm_), p = parse (seedPitch_);
    if (! r || ! p)
        return;
    if (onSeeds && ! (session_.request().seeds == riff::SeedSet { *r, *p }))
        onSeeds (*r, *p);
    refresh();
}

void TopBar::commitBpm()
{
    const auto v = parseInt (bpm_.getText(), 30, 400);
    bpm_.setError (! v);
    if (! v)
        return;
    session_.setParam ("global.bpm", *v);
    refresh();
}

void TopBar::togglePlay()
{
    if (! play_.isEnabled())
        return;
    auto& seq = engine_.sequencer();
    if (seq.isPlaying())
        seq.stop();
    else
        seq.play();
    refreshTransport();
}

void TopBar::refreshLevels() { volume_.setValue (settings_.masterLevel, juce::dontSendNotification); }

void TopBar::refresh()
{
    const auto ids = session_.presetIds();
    if (ids != presetIds_)
    {
        presetIds_ = ids;
        preset_.clear (juce::dontSendNotification);
        int n = 0;
        for (const auto& id : ids)
            preset_.addItem (juce::String::fromUTF8 (session_.presetName (id).c_str()), ++n);
    }
    int selected = -1;
    if (const auto* p = session_.preset())
        selected = (int) (std::find (ids.begin(), ids.end(), p->id) - ids.begin());
    preset_.setSelectedItemIndex (selected, juce::dontSendNotification);
    preset_.setEnabled (! ids.empty());

    const bool hasRiff = session_.hasRiff();
    const bool editable = hasRiff && ! session_.legacyRiff();
    const auto mode = session_.request().mode;
    modeRhythm_.setToggleState (mode == riff::Mode::RhythmOnly, juce::dontSendNotification);
    modePitch_.setToggleState (mode == riff::Mode::PitchOnly, juce::dontSendNotification);
    modeCoupled_.setToggleState (mode == riff::Mode::Coupled, juce::dontSendNotification);
    for (auto* c : std::initializer_list<juce::Component*> { &modeRhythm_, &modePitch_, &modeCoupled_, &seedRhythm_, &seedPitch_, &bpm_ })
        c->setEnabled (editable);
    seedRhythm_.show (hasRiff ? juce::String (session_.request().seeds.rhythm) : juce::String());
    seedPitch_.show (hasRiff ? juce::String (session_.request().seeds.pitch) : juce::String());
    bpm_.show (hasRiff ? juce::String (session_.result().riff.bpm) : juce::String());
    open_.setEnabled (! ids.empty());
    import_.setEnabled (! ids.empty());
    save_.setEnabled (hasRiff);

    const bool rl = session_.rhythmLocked(), pl = session_.pitchLocked();
    lockRhythm_.setToggleState (rl, juce::dontSendNotification);
    lockPitch_.setToggleState (pl, juce::dontSendNotification);
    lockRhythm_.setIcon (rl ? Icon::LockClosed : Icon::LockOpen);
    lockPitch_.setIcon (pl ? Icon::LockClosed : Icon::LockOpen);
    lockRhythm_.setEnabled (editable && mode != riff::Mode::PitchOnly);
    lockPitch_.setEnabled (editable && mode != riff::Mode::RhythmOnly);
    lockRhythm_.setTooltip (mode == riff::Mode::PitchOnly ? de ("Ohne Wirkung, solange nur Töne erzeugt werden.")
                                                          : de ("Hält den Rhythmus fest: Beim nächsten Neu-Erzeugen bleibt er gleich."));
    lockPitch_.setTooltip (mode == riff::Mode::RhythmOnly ? de ("Ohne Wirkung, solange nur Rhythmus erzeugt wird.")
                                                          : de ("Hält die Tonfolge fest: Dazu wird ein passender neuer Rhythmus gesucht."));

    const bool rhythmFixed = rl && mode != riff::Mode::PitchOnly, pitchFixed = pl && mode != riff::Mode::RhythmOnly;
    const bool all = ! editable || rhythmFixed == pitchFixed;
    regenerate_.setButtonText (editable && mode == riff::Mode::RhythmOnly  ? juce::String ("Rhythmus neu erzeugen")
                               : editable && mode == riff::Mode::PitchOnly ? de ("Töne neu erzeugen")
                               : all                                       ? juce::String ("Neu erzeugen")
                               : rhythmFixed                               ? de ("Töne neu erzeugen")
                                                                           : juce::String ("Rhythmus neu erzeugen"));
    regenerate_.setEnabled (session_.canRegenerate());
    regenerate_.setTooltip (session_.canRegenerate() ? de ("Erzeugt neu, was nicht gesperrt ist (Strg+G)")
                            : ids.empty()            ? de ("Ohne Preset lässt sich nichts erzeugen.")
                                                     : de ("Alles ist gesperrt. Eine Sperre lösen, um neu zu erzeugen."));
    refreshTransport();
}

void TopBar::refreshTransport()
{
    const bool device = engine_.hasDevice();
    for (auto* c : std::initializer_list<juce::Component*> { &loop_, &metronome_, &volume_ })
        c->setEnabled (device);
    play_.setEnabled (device && session_.hasRiff());
    rewind_.setEnabled (device && session_.hasRiff());
    const bool playing = engine_.sequencer().isPlaying();
    play_.setIcon (playing ? Icon::Stop : Icon::Play);
    play_.setTitle (playing ? "Stopp" : "Abspielen");
    play_.setTooltip (playing ? "Stopp (Leertaste)" : "Abspielen (Leertaste)");
}

void TopBar::paint (juce::Graphics& g)
{
    const auto& s = Look::of (*this);
    g.fillAll (s.panel);
    g.setColour (s.line);
    g.fillRect (0, metrics::topRow - 1, getWidth(), 1);
    g.fillRect (0, getHeight() - 1, getWidth(), 1);
    g.setColour (s.raised);
    g.fillRoundedRectangle (modeFrame_.toFloat(), s.radius + 1);
    g.setColour (s.border);
    g.drawRoundedRectangle (modeFrame_.toFloat().reduced (0.5f), s.radius + 1, s.borderWidth);
    Look::drawIcon (g, Icon::Volume, volumeIcon_.toFloat(), s.textSecondary.withMultipliedAlpha (volume_.isEnabled() ? 1.0f : s.disabledAlpha),
                    s.iconStroke);
}

void TopBar::resized()
{
    // The file buttons lose their captions (icon, tooltip and screen reader title stay) only when the first
    // row would otherwise overlap, e.g. with a wider system font than Segoe UI.
    for (const bool withText : { true, false })
    {
        open_.setButtonText (withText ? de ("Öffnen") : juce::String());
        import_.setButtonText (withText ? de ("Tab importieren") : juce::String());
        save_.setButtonText (withText ? juce::String ("Speichern") : juce::String());
        audio_.setButtonText (withText ? juce::String ("Audio") : juce::String());
        layoutRows();
        if (seedPitch_.getRight() + metrics::gap <= open_.getX())
            break;
    }
}

void TopBar::layoutRows()
{
    using namespace metrics;
    const auto place = [] (juce::Rectangle<int>& row, juce::Component& c, int width, int height, int gapAfter)
    {
        c.setBounds (row.removeFromLeft (width).withSizeKeepingCentre (width, height));
        row.removeFromLeft (gapAfter);
    };
    const auto placeRight = [] (juce::Rectangle<int>& row, juce::Component& c, int width, int height, int gapBefore)
    {
        c.setBounds (row.removeFromRight (width).withSizeKeepingCentre (width, height));
        row.removeFromRight (gapBefore);
    };
    const bool narrow = getWidth() < 1240;
    const int section = narrow ? 12 : 20;

    auto area = getLocalBounds().reduced (margin, 0);
    auto row = area.removeFromTop (topRow);
    placeRight (row, audio_, audio_.idealWidth(), control, 0);
    placeRight (row, save_, save_.idealWidth(), control, 0);
    placeRight (row, import_, import_.idealWidth(), control, 0);
    placeRight (row, open_, open_.idealWidth(), control, gap);
    place (row, presetLabel_, presetLabel_.idealWidth(), control, gap);
    // As wide as the longest preset name needs, so no name is cut off.
    int presetWidth = narrow ? 124 : 200;
    for (int i = 0; i < preset_.getNumItems(); ++i)
        presetWidth = juce::jmax (presetWidth, textWidth (Look::of (*this).body(), preset_.getItemText (i)) + 40);
    place (row, preset_, presetWidth, control, section);
    place (row, modeLabel_, modeLabel_.idealWidth(), control, gap);
    const int frameX = row.getX();
    row.removeFromLeft (2);
    for (auto* b : { &modeRhythm_, &modePitch_, &modeCoupled_ })
        place (row, *b, b->idealWidth(), control - 4, 0);
    modeFrame_ = { frameX, (topRow - control) / 2, row.getX() + 2 - frameX, control };
    row.removeFromLeft (2 + section);
    place (row, seedRhythmLabel_, seedRhythmLabel_.idealWidth(), control, gap);
    place (row, seedRhythm_, narrow ? 60 : 72, control, 12);
    place (row, seedPitchLabel_, seedPitchLabel_.idealWidth(), control, gap);
    place (row, seedPitch_, narrow ? 60 : 72, control, 0);

    row = area.removeFromTop (topRow);
    // Wide enough for the longest caption, so the row does not move when a lock changes.
    place (row, regenerate_, textWidth (Look::of (*this).body (true), "Rhythmus neu erzeugen") + 30, primary, gap);
    place (row, lockRhythm_, lockRhythm_.idealWidth(), control, gap);
    place (row, lockPitch_, lockPitch_.idealWidth(), control, 0);
    placeRight (row, volume_, narrow ? 84 : 104, control, 4);
    volumeIcon_ = row.removeFromRight (16).withSizeKeepingCentre (16, 16);
    row.removeFromRight (section);
    placeRight (row, metronome_, metronome_.idealWidth(), control, section);
    placeRight (row, bpm_, 48, control, gap);
    placeRight (row, bpmLabel_, bpmLabel_.idealWidth(), control, section);
    placeRight (row, loop_, loop_.idealWidth(), control, gap);
    placeRight (row, play_, 40, primary, 4);
    placeRight (row, rewind_, 32, primary, 0);
}
}
