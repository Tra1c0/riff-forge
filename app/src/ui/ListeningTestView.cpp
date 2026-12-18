#include "ui/ListeningTestView.h"

namespace riffapp
{
namespace
{
constexpr int kRow = 36, kPad = metrics::margin, kLabelWidth = 150, kScoreWidth = 44;

juce::String utf8 (const std::string& s) { return juce::String::fromUTF8 (s.c_str()); }

void collect (const juce::Component& c, juce::String& out)
{
    for (auto* child : c.getChildren())
    {
        if (! child->isVisible())
            continue;
        if (auto* l = dynamic_cast<TextLabel*> (child))
            out << l->text() << "\n";
        else if (auto* b = dynamic_cast<juce::Button*> (child))
            out << b->getButtonText() << "\n";
        else if (auto* cb = dynamic_cast<juce::ComboBox*> (child))
        {
            out << cb->getText() << "\n";
            for (int i = 0; i < cb->getNumItems(); ++i)
                out << cb->getItemText (i) << "\n";
        }
        else if (auto* te = dynamic_cast<juce::TextEditor*> (child))
            out << te->getText() << "\n";
        collect (*child, out);
    }
}
}

ListeningTestView::ListeningTestView (hoertest::Context ctx)
    : ctx_ (std::move (ctx)), heading_ (de ("Blinder Hörtest"), TextLabel::Tone::Primary), info_ ({}, TextLabel::Tone::Secondary),
      message_ ({}, TextLabel::Tone::Warn), countLabel_ (de ("Riffe je Band und Quelle")), bandsLabel_ ("Bands"),
      start_ ("ltStart", de ("Test starten"), AppButton::Kind::Primary), trialLabel_ ({}, TextLabel::Tone::Primary), guessLabel_ (de ("Welche Band?")),
      playLabel_ (de ("Hören")), wouldPlayLabel_ (de ("Würde ich spielen")), scoreLabels_ { TextLabel (de (hoertest::criterionName (0))), TextLabel (de (hoertest::criterionName (1))),
                                              TextLabel (de (hoertest::criterionName (2))), TextLabel (de (hoertest::criterionName (3))) },
      play_ ("ltPlay", de ("Abspielen"), AppButton::Kind::Secondary, Icon::Play), yes_ ("ltYes", "Ja", AppButton::Kind::Segment),
      no_ ("ltNo", "Nein", AppButton::Kind::Segment), back_ ("ltBack", de ("Zurück"), AppButton::Kind::Secondary),
      next_ ("ltNext", de ("Weiter"), AppButton::Kind::Secondary), evaluate_ ("ltEvaluate", "Auswerten", AppButton::Kind::Primary),
      progress_ ({}, TextLabel::Tone::Muted), savedLabel_ ({}, TextLabel::Tone::Muted),
      copy_ ("ltCopy", de ("Text kopieren"), AppButton::Kind::Secondary), close_ ("ltClose", de ("Schließen"), AppButton::Kind::Secondary)
{
    setComponentID ("listeningTest");
    trialLabel_.setComponentID ("ltTrialLabel");
    message_.setComponentID ("ltMessage");
    savedLabel_.setComponentID ("ltSaved");
    count_.setComponentID ("ltCount");
    guess_.setComponentID ("ltGuess");
    summary_.setComponentID ("ltSummary");

    // Setup page
    const auto* genre = [this]() -> const riff::style::GenreProfile*
    {
        for (const auto& g : ctx_.profile.genres)
            if (g.genre == ctx_.genre)
                return &g;
        return nullptr;
    }();
    info_.setText (de ("Genre: ") + utf8 (ctx_.genre) + de (", Signatur-Stärke ") + juce::String (ctx_.signature, 2).replaceCharacter ('.', ',')
                   + ", Abstand " + juce::String (ctx_.distance, 2).replaceCharacter ('.', ',') + de (" (aus dem Bereich „Stil aus Profil“)."));
    if (genre != nullptr)
        for (std::size_t i = 0; i < genre->bands.size(); ++i)
        {
            auto b = std::make_unique<AppButton> ("ltBand" + juce::String ((int) i), utf8 (genre->bands[i].band), AppButton::Kind::Toggle);
            b->setToggleState (true, juce::dontSendNotification);
            addChildComponent (*b);
            bandButtons_.push_back (std::move (b));
        }
    for (int n = 1; n <= 8; ++n)
        count_.addItem (juce::String (n), n);
    count_.setSelectedId (4, juce::dontSendNotification);
    count_.setTitle (de ("Riffe je Band und Quelle"));
    start_.onClick = [this] { start(); };
    start_.setEnabled (! bandButtons_.empty());

    // Trial page
    for (int c = 0; c < hoertest::kCriteria; ++c)
        for (int v = 0; v < 5; ++v)
        {
            auto b = std::make_unique<AppButton> ("ltScore" + juce::String (c) + "_" + juce::String (v + 1), juce::String (v + 1), AppButton::Kind::Segment);
            b->setTooltip (de (hoertest::criterionName (c)) + de (": 1 = gar nicht, 5 = sehr"));
            b->onClick = [this, c, v] { setScore (c, v + 1); };
            addChildComponent (*b);
            scoreButtons_[(std::size_t) c][(std::size_t) v] = std::move (b);
        }
    play_.onClick = [this] { togglePlay(); };
    yes_.onClick = [this] { setWouldPlay (1); };
    no_.onClick = [this] { setWouldPlay (0); };
    back_.onClick = [this] { if (current_ > 0) { leaveTrial(); showTrial (current_ - 1); } };
    next_.onClick = [this] { if (test_ != nullptr && current_ + 1 < test_->size()) { leaveTrial(); showTrial (current_ + 1); } };
    evaluate_.onClick = [this] { evaluate(); };
    guess_.setTitle (de ("Welche Band?"));
    guess_.onChange = [this]
    {
        if (updatingGuess_ || test_ == nullptr)
            return;
        const auto id = guess_.getSelectedId();
        const auto& bands = test_->bands();
        test_->ratings (current_).guess = id == 0 ? std::string() : id > (int) bands.size() ? std::string (hoertest::kDontKnow) : bands[(std::size_t) id - 1];
        refreshTrial();
    };

    // Summary page
    summary_.setMultiLine (true, true);
    summary_.setReadOnly (true);
    summary_.setCaretVisible (false);
    summary_.setScrollbarsShown (true);
    {
        const auto& st = Look::of (*this);
        summary_.setFont (juce::Font (juce::FontOptions().withName (juce::Font::getDefaultMonospacedFontName()).withPointHeight (st.sizeLabel)));
        summary_.setColour (juce::TextEditor::textColourId, st.text);
    }
    copy_.onClick = [this] { juce::SystemClipboard::copyTextToClipboard (summary_.getText()); };
    close_.onClick = [this] { close(); };

    for (auto* c : std::initializer_list<juce::Component*> { &heading_, &info_, &message_, &countLabel_, &bandsLabel_, &count_, &start_, &trialLabel_, &guessLabel_,
                                                             &playLabel_, &wouldPlayLabel_, &play_, &yes_, &no_, &back_, &next_, &evaluate_, &guess_, &progress_, &summary_,
                                                             &savedLabel_, &copy_, &close_ })
        addChildComponent (c);
    for (auto& l : scoreLabels_)
        addChildComponent (l);
    setSize (640, 640);
    showPage (Page::Setup);
    startTimer (150);
}

ListeningTestView::~ListeningTestView()
{
    if (ctx_.player.stop)
        ctx_.player.stop();
}

std::vector<juce::Component*> ListeningTestView::pageComponents (Page p) const
{
    std::vector<juce::Component*> v;
    const auto add = [&v] (juce::Component& c) { v.push_back (&c); };
    if (p == Page::Setup)
    {
        for (auto* c : std::initializer_list<juce::Component*> { const_cast<TextLabel*> (&info_), const_cast<TextLabel*> (&message_),
                                                                 const_cast<TextLabel*> (&countLabel_), const_cast<TextLabel*> (&bandsLabel_),
                                                                 const_cast<juce::ComboBox*> (&count_), const_cast<AppButton*> (&start_) })
            v.push_back (c);
        for (const auto& b : bandButtons_)
            add (*b);
    }
    else if (p == Page::Trial)
    {
        for (auto* c : std::initializer_list<juce::Component*> { const_cast<TextLabel*> (&trialLabel_), const_cast<TextLabel*> (&playLabel_), const_cast<TextLabel*> (&wouldPlayLabel_),
                                                                 const_cast<AppButton*> (&play_), const_cast<AppButton*> (&yes_), const_cast<AppButton*> (&no_),
                                                                 const_cast<AppButton*> (&back_), const_cast<AppButton*> (&next_),
                                                                 const_cast<AppButton*> (&evaluate_), const_cast<TextLabel*> (&progress_) })
            v.push_back (c);
        for (auto& l : scoreLabels_)
            v.push_back (const_cast<TextLabel*> (&l));
        for (const auto& row : scoreButtons_)
            for (const auto& b : row)
                v.push_back (b.get());
        if (test_ != nullptr && test_->asksBand())
        {
            v.push_back (const_cast<TextLabel*> (&guessLabel_));
            v.push_back (const_cast<juce::ComboBox*> (&guess_));
        }
    }
    else
        for (auto* c : std::initializer_list<juce::Component*> { const_cast<juce::TextEditor*> (&summary_), const_cast<TextLabel*> (&savedLabel_),
                                                                 const_cast<AppButton*> (&copy_), const_cast<AppButton*> (&close_) })
            v.push_back (c);
    return v;
}

void ListeningTestView::showPage (Page p)
{
    for (auto page : { Page::Setup, Page::Trial, Page::Summary })
        for (auto* c : pageComponents (page))
            c->setVisible (false);
    page_ = p;
    for (auto* c : pageComponents (p))
        c->setVisible (true);
    heading_.setVisible (true);
    heading_.setText (p == Page::Summary ? de ("Blinder Hörtest – Auswertung") : de ("Blinder Hörtest"));
    resized();
    repaint();
}

void ListeningTestView::start()
{
    hoertest::Setup s;
    s.genre = ctx_.genre;
    for (std::size_t i = 0; i < bandButtons_.size(); ++i)
        if (bandButtons_[i]->getToggleState())
            s.bands.push_back (bandButtons_[i]->getButtonText().toStdString());
    s.perBand = count_.getSelectedId() > 0 ? count_.getSelectedId() : 4;
    s.signature = ctx_.signature;
    s.distance = ctx_.distance;
    s.seed = ctx_.seed;
    if (s.bands.empty())
        return message_.setText (de ("Bitte mindestens eine Band wählen."));
    auto built = hoertest::buildTrials (ctx_.profile, s, ctx_.generator);
    if (built.trials.empty())
    {
        juce::String text = de ("Es kam kein Riff-Paar zusammen.");
        for (const auto& n : built.notes)
            text << " " << utf8 (n);
        return message_.setText (text);
    }
    message_.setText ({});
    test_ = std::make_unique<hoertest::Test> (std::move (built), std::move (s), ctx_.profile.hash);
    {
        // Message about what was skipped stays on the setup page; the test itself starts at once.
        const auto& b = test_->built();
        juce::String text;
        if (b.failedRequests > 0)
            text << b.failedRequests << de (" Anfragen an den Erzeuger ohne Riff übersprungen. ");
        for (const auto& n : b.notes)
            text << utf8 (n) << " ";
        message_.setText (text.trim());
    }
    showPage (Page::Trial);
    showTrial (0);
}

void ListeningTestView::leaveTrial()
{
    if (ctx_.player.stop)
        ctx_.player.stop();
}

void ListeningTestView::showTrial (std::size_t i)
{
    current_ = i;
    updatingGuess_ = true;
    guess_.clear (juce::dontSendNotification);
    if (test_->asksBand())
    {
        int id = 0;
        for (const auto& b : test_->bands())
            guess_.addItem (utf8 (b), ++id);
        guess_.addItem (de ("weiß nicht"), ++id);
        guess_.setTextWhenNothingSelected (de ("bitte wählen"));
        const auto& g = test_->ratings (i).guess;
        int sel = 0;
        if (g == hoertest::kDontKnow)
            sel = id;
        for (std::size_t k = 0; k < test_->bands().size(); ++k)
            if (test_->bands()[k] == g)
                sel = (int) k + 1;
        guess_.setSelectedId (sel, juce::dontSendNotification);
    }
    updatingGuess_ = false;
    refreshTrial();
}

void ListeningTestView::refreshTrial()
{
    if (test_ == nullptr)
        return;
    trialLabel_.setText (utf8 (test_->label (current_)));
    const auto& r = test_->ratings (current_);
    for (int c = 0; c < hoertest::kCriteria; ++c)
        for (int v = 0; v < 5; ++v)
            scoreButtons_[(std::size_t) c][(std::size_t) v]->setToggleState (r.score[(std::size_t) c] == v + 1, juce::dontSendNotification);
    yes_.setToggleState (r.wouldPlay == 1, juce::dontSendNotification);
    no_.setToggleState (r.wouldPlay == 0, juce::dontSendNotification);
    back_.setEnabled (current_ > 0);
    next_.setEnabled (current_ + 1 < test_->size());
    const int open = test_->incomplete();
    progress_.setText (open == 0 ? de ("Alle Riffe sind bewertet.") : juce::String (open) + (open == 1 ? de (" Riff noch nicht vollständig bewertet.") : de (" Riffe noch nicht vollständig bewertet.")));
    play_.setButtonText (ctx_.player.playing && ctx_.player.playing() ? de ("Stopp") : de ("Abspielen"));
    play_.setIcon (ctx_.player.playing && ctx_.player.playing() ? Icon::Stop : Icon::Play);
}

void ListeningTestView::setScore (int criterion, int value)
{
    if (test_ == nullptr)
        return;
    test_->ratings (current_).score[(std::size_t) criterion] = value;
    refreshTrial();
}

void ListeningTestView::setWouldPlay (int value)
{
    if (test_ == nullptr)
        return;
    test_->ratings (current_).wouldPlay = value;
    refreshTrial();
}

void ListeningTestView::togglePlay()
{
    if (test_ == nullptr || ! ctx_.player.play)
        return;
    if (ctx_.player.playing && ctx_.player.playing())
        return leaveTrial(), refreshTrial();
    const auto& t = test_->trial (current_);
    ctx_.player.play (hoertest::performanceFor (t), t.riff.bpm);
    refreshTrial();
}

void ListeningTestView::evaluate()
{
    if (test_ == nullptr)
        return;
    leaveTrial();
    const auto stamp = ctx_.timestamp ? ctx_.timestamp() : juce::Time::getCurrentTime().formatted ("%Y-%m-%d %H-%M").toStdString();
    saved_ = hoertest::writeResult (*test_, ctx_.resultsDir, stamp);
    summary_.setText (utf8 (test_->summaryText()), false);
    summary_.moveCaretToTop (false);
    savedLabel_.setText (saved_.empty() ? de ("Die Ergebnisse konnten nicht gespeichert werden.")
                                        : de ("Gespeichert: ") + juce::String (saved_.string()));
    savedLabel_.setTone (saved_.empty() ? TextLabel::Tone::Warn : TextLabel::Tone::Muted);
    showPage (Page::Summary);
}

void ListeningTestView::close()
{
    leaveTrial();
    if (onClose)
        return onClose();
    if (auto* w = findParentComponentOfClass<juce::DialogWindow>())
        w->exitModalState (0);
}

void ListeningTestView::timerCallback()
{
    if (page_ == Page::Trial && test_ != nullptr)
    {
        const bool playing = ctx_.player.playing && ctx_.player.playing();
        if (playing != (play_.getButtonText() == de ("Stopp")))
            refreshTrial();
    }
}

juce::String ListeningTestView::shownText() const
{
    juce::String s;
    collect (*this, s);
    return s;
}

void ListeningTestView::paint (juce::Graphics& g) { g.fillAll (Look::of (*this).panel); }

void ListeningTestView::resized()
{
    auto area = getLocalBounds().reduced (kPad);
    heading_.setBounds (area.removeFromTop (kRow));
    if (page_ == Page::Setup)
    {
        info_.setBounds (area.removeFromTop (kRow));
        area.removeFromTop (metrics::gap);
        bandsLabel_.setBounds (area.removeFromTop (kRow));
        for (auto& b : bandButtons_)
            b->setBounds (area.removeFromTop (metrics::control).withTrimmedBottom (2).withWidth (280));
        area.removeFromTop (metrics::gap);
        auto row = area.removeFromTop (kRow);
        countLabel_.setBounds (row.removeFromLeft (200));
        count_.setBounds (row.removeFromLeft (80).reduced (0, 4));
        area.removeFromTop (metrics::gap);
        start_.setBounds (area.removeFromTop (metrics::primary).withWidth (180));
        area.removeFromTop (metrics::gap);
        message_.setBounds (area.removeFromTop (3 * kRow));
    }
    else if (page_ == Page::Trial)
    {
        trialLabel_.setBounds (area.removeFromTop (kRow));
        auto row = area.removeFromTop (kRow + 8);
        playLabel_.setBounds (row.removeFromLeft (kLabelWidth));
        play_.setBounds (row.removeFromLeft (160).reduced (0, 4));
        area.removeFromTop (metrics::gap);
        for (int c = 0; c < hoertest::kCriteria; ++c)
        {
            row = area.removeFromTop (kRow);
            scoreLabels_[(std::size_t) c].setBounds (row.removeFromLeft (kLabelWidth));
            for (auto& b : scoreButtons_[(std::size_t) c])
                b->setBounds (row.removeFromLeft (kScoreWidth).reduced (2, 3));
        }
        row = area.removeFromTop (kRow);
        wouldPlayLabel_.setBounds (row.removeFromLeft (kLabelWidth));
        yes_.setBounds (row.removeFromLeft (kScoreWidth + 8).reduced (2, 3));
        no_.setBounds (row.removeFromLeft (kScoreWidth + 8).reduced (2, 3));
        if (test_ != nullptr && test_->asksBand())
        {
            row = area.removeFromTop (kRow);
            guessLabel_.setBounds (row.removeFromLeft (kLabelWidth));
            guess_.setBounds (row.removeFromLeft (240).reduced (0, 3));
        }
        area.removeFromTop (metrics::gap);
        progress_.setBounds (area.removeFromTop (kRow));
        auto nav = area.removeFromBottom (metrics::primary);
        back_.setBounds (nav.removeFromLeft (110));
        nav.removeFromLeft (metrics::gap);
        next_.setBounds (nav.removeFromLeft (110));
        evaluate_.setBounds (nav.removeFromRight (140));
    }
    else
    {
        auto nav = area.removeFromBottom (metrics::primary);
        close_.setBounds (nav.removeFromRight (120));
        nav.removeFromRight (metrics::gap);
        copy_.setBounds (nav.removeFromRight (140));
        savedLabel_.setBounds (area.removeFromBottom (kRow));
        summary_.setBounds (area);
    }
}
}
