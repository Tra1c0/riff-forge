#include "ui/MidiDragButton.h"

#include "export/MidiFileWriter.h"
#include "export/ProjectFiles.h"

namespace riffapp
{
MidiDragButton::MidiDragButton (const Session& s) : session_ (s)
{
    setComponentID ("midiDrag");
    setTitle ("MIDI ziehen");
    setTooltip (de ("Mit gedrückter Maus auf eine Spur im Musikprogramm ziehen, zum Beispiel in Cubase. Gitarre und Schlagzeug sind getrennte Spuren."));
    setMouseCursor (juce::MouseCursor::DraggingHandCursor);
    startDrag = [this] (const juce::File& f)
    { juce::DragAndDropContainer::performExternalDragDropOfFiles ({ f.getFullPathName() }, false, this); };
}

void MidiDragButton::beginDrag()
{
    if (! session_.hasRiff())
        return;
    const auto file = writeTempMidi (session_.exportPerformance(), exportName (session_));
    if (file.existsAsFile())
        startDrag (file);
    else if (onError)
        onError (de ("Die MIDI-Datei zum Ziehen ließ sich nicht anlegen."));
}

void MidiDragButton::mouseDrag (const juce::MouseEvent& e)
{
    if (dragging_ || ! isEnabled() || ! e.mouseWasDraggedSinceMouseDown())
        return;
    dragging_ = true;                           // one file per drag
    beginDrag();
}

int MidiDragButton::idealWidth() const { return textWidth (Look::of (*this).body (true), "MIDI ziehen") + 40; }

void MidiDragButton::paint (juce::Graphics& g)
{
    const auto& s = Look::of (*this);
    const float alpha = isEnabled() ? 1.0f : s.disabledAlpha;
    const auto box = getLocalBounds().toFloat().reduced (0.5f);
    g.setColour ((isEnabled() && isMouseOver() ? s.hover : s.raised).withMultipliedAlpha (alpha));
    g.fillRoundedRectangle (box, s.radius);
    juce::Path outline, dashed;
    outline.addRoundedRectangle (box, s.radius);
    const float dashes[] = { 4, 3 };
    juce::PathStrokeType (s.borderWidth).createDashedStroke (dashed, outline, dashes, 2);
    g.setColour (s.textMuted.withMultipliedAlpha (alpha));
    g.fillPath (dashed);
    auto area = getLocalBounds().withTrimmedLeft (8);
    Look::drawIcon (g, Icon::Grip, area.removeFromLeft (16).toFloat().withSizeKeepingCentre (16, 16), s.textSecondary.withMultipliedAlpha (alpha), s.iconStroke);
    area.removeFromLeft (4);
    g.setColour (s.text.withMultipliedAlpha (alpha));
    g.setFont (s.body (true));
    g.drawText ("MIDI ziehen", area, juce::Justification::centredLeft, false);
}
}
