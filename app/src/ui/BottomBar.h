#pragma once

#include "export/ProjectFiles.h"
#include "state/Session.h"
#include "ui/MidiDragButton.h"

namespace riffapp
{
/** Variation, undo and redo, export. */
class BottomBar : public juce::Component, private Session::Listener
{
public:
    explicit BottomBar (Session&);
    ~BottomBar() override;

    /** The owner decides whether to ask before hand edits get lost; without one the variation runs at once. */
    std::function<void (riff::Op, int slot)> onVariation;
    std::function<void (ExportKind)> onExport;
    std::function<void()> onCopyTab;

    /** The chosen operator with its value in the units of the core. */
    riff::Op chosenOperator() const;
    void showExportMenu();
    MidiDragButton& midiDrag() { return drag_; }

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void sessionChanged (unsigned) override { refresh(); }
    void refresh();
    void refreshValue (bool reset);
    void apply();

    Session& session_;
    TextLabel operatorLabel_, valueLabel_, slotLabel_;
    juce::ComboBox operator_, slot_;
    Field value_ { "operatorValue", false };
    AppButton apply_, undo_, redo_, export_;
    MidiDragButton drag_;
    std::vector<riff::SlotPlan> slots_;
};
}
