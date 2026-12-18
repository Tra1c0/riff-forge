#pragma once

#include "state/ListeningTest.h"
#include "ui/Widgets.h"

#include <array>
#include <memory>
#include <optional>
#include <vector>

namespace riffapp
{
/** Content of the window "Blinder Hörtest": setup, one trial at a time, then the summary.
    During the test only "Riff n von N" is shown about a riff; source, band and song appear after "Auswerten". */
class ListeningTestView : public juce::Component, private juce::Timer
{
public:
    enum class Page { Setup, Trial, Summary };

    explicit ListeningTestView (hoertest::Context);
    ~ListeningTestView() override;

    /** Called by "Schließen"; without it the surrounding dialog window is closed. */
    std::function<void()> onClose;

    Page page() const { return page_; }
    /** Mutable so that tests can set ratings without clicking. */
    hoertest::Test* test() const { return test_.get(); }
    /** Where the results were saved; empty before the summary or if saving failed. */
    const std::filesystem::path& savedTo() const { return saved_; }
    /** All text a user can read on the current page (labels, buttons, dropdown items), for tests. */
    juce::String shownText() const;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void showPage (Page);
    void start();
    void showTrial (std::size_t);
    void leaveTrial();
    void setScore (int criterion, int value);
    void setWouldPlay (int value);
    void refreshTrial();
    void togglePlay();
    void evaluate();
    void close();
    void timerCallback() override;
    std::vector<juce::Component*> pageComponents (Page) const;

    hoertest::Context ctx_;
    Page page_ = Page::Setup;
    std::unique_ptr<hoertest::Test> test_;
    std::size_t current_ = 0;
    std::filesystem::path saved_;

    TextLabel heading_, info_, message_, countLabel_, bandsLabel_;
    std::vector<std::unique_ptr<AppButton>> bandButtons_;
    juce::ComboBox count_;
    AppButton start_;

    TextLabel trialLabel_, guessLabel_, playLabel_, wouldPlayLabel_;
    std::array<TextLabel, hoertest::kCriteria> scoreLabels_;
    std::array<std::array<std::unique_ptr<AppButton>, 5>, hoertest::kCriteria> scoreButtons_;
    AppButton play_, yes_, no_, back_, next_, evaluate_;
    juce::ComboBox guess_;
    TextLabel progress_;

    juce::TextEditor summary_;
    TextLabel savedLabel_;
    AppButton copy_, close_;
    bool updatingGuess_ = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ListeningTestView)
};
}
