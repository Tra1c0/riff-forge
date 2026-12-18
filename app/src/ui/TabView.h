#pragma once

#include "audio/AudioEngine.h"
#include "state/Session.h"
#include "ui/TabLayout.h"
#include "ui/Widgets.h"

#include <set>

namespace riffapp
{
/** Tablature with rhythm notation: shows the riff, the playing position and the selected event, takes hand edits. */
class TabView : public juce::Component, private Session::Listener, private juce::Timer
{
public:
    TabView (Session&, AudioEngine&);
    ~TabView() override;

    /** The owner decides whether to ask before hand edits get lost. */
    std::function<void (int bar)> onRegenerateBar;
    /** The "Prüfliste" button in the band of an imported tab. */
    std::function<void()> onShowIssues;

    int selectedEvent() const { return selected_; }
    void selectEvent (int);
    /** Scrolls the system with this bar into view. */
    void showBar (int bar);
    const TabLayoutResult& layout() const { return layout_; }
    /** Reads the position of the sequencer; called by the timer. */
    void updatePlayhead();
    std::optional<juce::Point<float>> playhead() const { return playhead_; }
    juce::String selectionText() const;

    void paint (juce::Graphics&) override;
    void resized() override;
    bool keyPressed (const juce::KeyPress&) override;

private:
    /** The drawing itself, inside the viewport. */
    class Canvas : public juce::Component, public juce::TooltipClient
    {
    public:
        explicit Canvas (TabView& owner) : owner_ (owner) { setWantsKeyboardFocus (true); setComponentID ("tabCanvas"); }
        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override;
        bool keyPressed (const juce::KeyPress& k) override { return owner_.keyPressed (k); }
        void focusGained (FocusChangeType) override { repaint(); }
        void focusLost (FocusChangeType) override { repaint(); }
        juce::String getTooltip() override;

    private:
        void paintSystem (juce::Graphics&, const TabSystem&) const;
        void paintMarks (juce::Graphics&, const TabSystem&) const;
        void paintNumbers (juce::Graphics&, const TabSystem&) const;
        void paintRhythm (juce::Graphics&, const TabSystem&) const;
        TabView& owner_;
    };

    void sessionChanged (unsigned) override;
    void timerCallback() override { updatePlayhead(); }
    void rebuild();
    void placeBarButtons();
    void placeIssuesButton();
    void describe();
    void edit (riff::EditKind, int value = 0);
    void revealSystem (const TabSystem&);
    juce::String headline() const;

    Session& session_;
    AudioEngine& engine_;
    TabLayoutResult layout_;
    std::set<int> hardBars_;                    // bars with too many position shifts
    int selected_ = -1;
    bool editing_ = false;
    std::optional<juce::Point<float>> playhead_;
    juce::Viewport view_;
    Canvas canvas_;
    juce::OwnedArray<AppButton> barButtons_;
    AppButton issues_;
};
}
