#pragma once

#include "riffimport/StyleGenerate.h"
#include "ui/Widgets.h"

#include <optional>

namespace riffapp
{
/** Small foldable area "Stil aus Profil": genre, band, riff type, strength sliders and the generate button.
    Holds the loaded profile (private data: kept in memory only, never written anywhere). */
class StylePanel : public juce::Component
{
public:
    StylePanel();

    std::function<void()> onGenerate, onChooseProfile, onListeningTest;
    /** The wanted height changed (folded or unfolded); the owner places the panel again. */
    std::function<void()> onHeightChanged;

    /** A profile (or none, with the German reason) replaces the old one and fills the dropdowns. */
    void setProfile (std::optional<riff::style::StyleProfile>, const juce::String& message);
    const riff::style::StyleProfile* profile() const { return profile_ ? &*profile_ : nullptr; }
    /** What the controls say; the seed is left for the owner. */
    riff::style::StyleRequest request() const;
    const juce::String& statusText() const { return status_; }

    bool isOpen() const { return open_; }
    void setOpen (bool);
    int preferredHeight() const;
    /** Genre the controls say (empty without a profile). */
    std::string genreName() const { auto* g = genre(); return g != nullptr ? g->genre : std::string(); }

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void fillGenres();
    void fillBands();
    void fillTypes();
    const riff::style::GenreProfile* genre() const;
    const riff::style::BandProfile* band() const;
    void refreshValues();

    std::optional<riff::style::StyleProfile> profile_;
    juce::String status_;
    bool open_ = false;
    AppButton header_, generate_, load_, listening_;
    TextLabel genreLabel_, bandLabel_, typeLabel_, signatureLabel_, distanceLabel_, signatureValue_, distanceValue_;
    juce::ComboBox genre_, band_, type_;
    AppSlider signature_, distance_;
};
}
