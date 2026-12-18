#pragma once

#include "state/Session.h"
#include "ui/Widgets.h"

namespace riffapp
{
/** Field to drag: creates a MIDI file and hands it to another program, for example onto a track in Cubase. */
class MidiDragButton : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit MidiDragButton (const Session&);

    /** Starts the drag of the operating system; tests replace it. */
    std::function<void (const juce::File&)> startDrag;
    std::function<void (const juce::String&)> onError;
    void beginDrag();
    int idealWidth() const;

    void paint (juce::Graphics&) override;
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override { repaint(); }
    void mouseDown (const juce::MouseEvent&) override { dragging_ = false; }
    void mouseDrag (const juce::MouseEvent&) override;

private:
    const Session& session_;
    bool dragging_ = false;
};
}
