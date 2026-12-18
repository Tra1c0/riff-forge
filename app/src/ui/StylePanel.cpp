#include "ui/StylePanel.h"

namespace riffapp
{
namespace
{
constexpr int kRow = metrics::control + 4, kStatus = 48, kLabelWidth = 96, kValueWidth = 34, kHeader = 32;

juce::String decimal (double v) { return juce::String (v, 2).replaceCharacter ('.', ','); }
}

StylePanel::StylePanel()
    : header_ ("styleHeader", de ("Stil aus Profil"), AppButton::Kind::Header),
      generate_ ("styleGenerate", de ("Aus Profil erzeugen"), AppButton::Kind::Primary),
      load_ ("styleLoad", de ("Profil laden …"), AppButton::Kind::Secondary),
      listening_ ("styleListening", de ("Blinder Hörtest …"), AppButton::Kind::Secondary),
      genreLabel_ ("Genre"), bandLabel_ ("Band"), typeLabel_ ("Riff-Art"), signatureLabel_ (de ("Signatur-Stärke")), distanceLabel_ ("Abstand"),
      signatureValue_ ({}, TextLabel::Tone::Muted), distanceValue_ ({}, TextLabel::Tone::Muted), signature_ ("styleSignature"), distance_ ("styleDistance")
{
    setComponentID ("stylePanel");
    genre_.setComponentID ("styleGenre");
    band_.setComponentID ("styleBand");
    type_.setComponentID ("styleType");
    header_.setIcon (Icon::ChevronRight);
    header_.setTooltip (de ("Neue Riffs im Stil einer Band erzeugen, aus einem Stilprofil von riffimport"));
    header_.onClick = [this] { setOpen (! open_); };

    genre_.setTitle ("Genre");
    genre_.setTooltip (de ("Das Genre im Stilprofil"));
    band_.setTitle ("Band");
    band_.setTooltip (de ("Die Band, in deren Stil das Riff entsteht"));
    type_.setTitle ("Riff-Art");
    type_.setTooltip (de ("Welche Art Riff der Band gespielt wird. „alle“ lässt die Wahl offen."));
    genre_.onChange = [this] { fillBands(); };
    band_.onChange = [this] { fillTypes(); };

    signature_.setTitle (de ("Signatur-Stärke"));
    signature_.setTooltip (de ("0 trifft das Typische des Genres, 1 die Band wie gemessen, bis 2 überzeichnet die Eigenheiten der Band."));
    signature_.setRange (0.0, 2.0, 0.05);
    signature_.setDoubleClickReturnValue (true, 1.0);
    signature_.setValue (1.0, juce::dontSendNotification);
    signature_.onPreview = [this] { refreshValues(); };
    distance_.setTitle ("Abstand");
    distance_.setTooltip (de ("0 bleibt beim Üblichen der Riff-Art, bis 1 geht bewusst weiter weg: flachere Wahl, Rahmen aus der Band."));
    distance_.setRange (0.0, 1.0, 0.05);
    distance_.setDoubleClickReturnValue (true, 0.0);
    distance_.setValue (0.0, juce::dontSendNotification);
    distance_.onPreview = [this] { refreshValues(); };

    generate_.setTooltip (de ("Erzeugt ein neues Riff im Stil der gewählten Band und zeigt es wie einen importierten Tab"));
    generate_.onClick = [this] { if (onGenerate) onGenerate(); };
    load_.setTooltip (de ("Eine andere Profildatei (profil.json) laden"));
    load_.onClick = [this] { if (onChooseProfile) onChooseProfile(); };

    listening_.setTooltip (de ("Echte und erzeugte Riffs der Bands blind anhören und bewerten"));
    listening_.onClick = [this] { if (onListeningTest) onListeningTest(); };

    for (auto* c : std::initializer_list<juce::Component*> { &header_, &genreLabel_, &bandLabel_, &typeLabel_, &signatureLabel_, &distanceLabel_,
                                                             &signatureValue_, &distanceValue_, &genre_, &band_, &type_, &signature_, &distance_,
                                                             &generate_, &load_, &listening_ })
        addChildComponent (c);
    header_.setVisible (true);
    setProfile (std::nullopt, de ("Kein Stilprofil geladen – erst riffimport korpus und riffimport profil laufen lassen"));
    refreshValues();
    setOpen (false);
}

const riff::style::GenreProfile* StylePanel::genre() const
{
    if (! profile_)
        return nullptr;
    const auto i = genre_.getSelectedItemIndex();
    return i >= 0 && i < (int) profile_->genres.size() ? &profile_->genres[(size_t) i] : nullptr;
}

const riff::style::BandProfile* StylePanel::band() const
{
    const auto* g = genre();
    const auto i = band_.getSelectedItemIndex();
    return g != nullptr && i >= 0 && i < (int) g->bands.size() ? &g->bands[(size_t) i] : nullptr;
}

void StylePanel::setProfile (std::optional<riff::style::StyleProfile> p, const juce::String& message)
{
    profile_ = std::move (p);
    status_ = message;
    fillGenres();
    repaint();
}

void StylePanel::fillGenres()
{
    genre_.clear (juce::dontSendNotification);
    if (profile_)
    {
        int id = 0;
        for (const auto& g : profile_->genres)
            genre_.addItem (juce::String::fromUTF8 (g.genre.c_str()), ++id);
        genre_.setSelectedItemIndex (profile_->genres.empty() ? -1 : 0, juce::dontSendNotification);
    }
    fillBands();
}

void StylePanel::fillBands()
{
    band_.clear (juce::dontSendNotification);
    if (const auto* g = genre())
    {
        int id = 0;
        for (const auto& b : g->bands)
            band_.addItem (juce::String::fromUTF8 (b.band.c_str()), ++id);
        band_.setSelectedItemIndex (g->bands.empty() ? -1 : 0, juce::dontSendNotification);
    }
    fillTypes();
}

void StylePanel::fillTypes()
{
    type_.clear (juce::dontSendNotification);
    const auto* b = band();
    if (b != nullptr)
    {
        type_.addItem ("alle", 1);
        int id = 1;
        for (const auto& t : b->types)
            type_.addItem (juce::String::fromUTF8 (t.name.c_str()), ++id);
        type_.setSelectedItemIndex (0, juce::dontSendNotification);
    }
    for (auto* c : std::initializer_list<juce::Component*> { &genre_, &band_, &type_, &generate_, &listening_ })
        c->setEnabled (b != nullptr);
}

riff::style::StyleRequest StylePanel::request() const
{
    riff::style::StyleRequest r;
    if (const auto* g = genre())
        r.genre = g->genre;
    if (const auto* b = band())
        r.band = b->band;
    r.type = type_.getSelectedId() - 2;         // "alle" is id 1 = -1; riff type k has id k + 2
    r.signature = signature_.getValue();
    r.distance = distance_.getValue();
    return r;
}

void StylePanel::refreshValues()
{
    signatureValue_.setText (decimal (signature_.getValue()));
    distanceValue_.setText (decimal (distance_.getValue()));
}

void StylePanel::setOpen (bool o)
{
    open_ = o;
    header_.setIcon (o ? Icon::ChevronDown : Icon::ChevronRight);
    for (auto* c : std::initializer_list<juce::Component*> { &genreLabel_, &bandLabel_, &typeLabel_, &signatureLabel_, &distanceLabel_, &signatureValue_,
                                                             &distanceValue_, &genre_, &band_, &type_, &signature_, &distance_, &generate_, &load_, &listening_ })
        c->setVisible (o);
    resized();
    if (onHeightChanged)
        onHeightChanged();
    repaint();
}

int StylePanel::preferredHeight() const
{
    return open_ ? kHeader + kStatus + 5 * kRow + 2 + 3 * metrics::control + 8 + 8 : kHeader;
}

void StylePanel::paint (juce::Graphics& g)
{
    const auto& s = Look::of (*this);
    g.fillAll (s.panel);
    g.setColour (s.line);
    g.fillRect (0, 0, getWidth() - 1, 1);
    g.fillRect (getWidth() - 1, 0, 1, getHeight());
    if (! open_)
        return;
    g.setColour (profile_ ? s.textMuted : s.warn);
    g.setFont (s.small());
    g.drawFittedText (status_, getLocalBounds().withTrimmedRight (1).withTrimmedLeft (metrics::margin).withTrimmedRight (12).withTop (kHeader).withHeight (kStatus),
                      juce::Justification::centredLeft, 3, 1.0f);
}

void StylePanel::resized()
{
    auto area = getLocalBounds().withTrimmedRight (1);
    header_.setBounds (area.removeFromTop (kHeader));
    if (! open_)
        return;
    area.removeFromTop (kStatus);
    area = area.withTrimmedLeft (metrics::margin).withTrimmedRight (12);
    const auto row = [&] (juce::Component& label, juce::Component& box, juce::Component* value = nullptr)
    {
        auto r = area.removeFromTop (kRow).withTrimmedBottom (4);
        label.setBounds (r.removeFromLeft (kLabelWidth));
        if (value != nullptr)
            value->setBounds (r.removeFromRight (kValueWidth));
        box.setBounds (r);
    };
    row (genreLabel_, genre_);
    row (bandLabel_, band_);
    row (typeLabel_, type_);
    row (signatureLabel_, signature_, &signatureValue_);
    row (distanceLabel_, distance_, &distanceValue_);
    area.removeFromTop (2);
    generate_.setBounds (area.removeFromTop (metrics::control));
    area.removeFromTop (4);
    load_.setBounds (area.removeFromTop (metrics::control));
    area.removeFromTop (4);
    listening_.setBounds (area.removeFromTop (metrics::control));
}
}
