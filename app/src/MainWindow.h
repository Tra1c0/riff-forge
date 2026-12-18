#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace riffapp
{
/** Top-level window: native title bar, resizable, empty content for now. */
class MainWindow : public juce::DocumentWindow
{
public:
    explicit MainWindow (juce::String name);

    void closeButtonPressed() override;

private:
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MainWindow)
};
}