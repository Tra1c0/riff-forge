#pragma once

#include "audio/AudioEngine.h"

#include <juce_gui_basics/juce_gui_basics.h>

namespace riffapp
{
/** Top-level window: native title bar, resizable. The content is a temporary test
    button that plays a fixed riff in a loop; phase 7 replaces it. */
class MainWindow : public juce::DocumentWindow
{
public:
    /** The engine must outlive the window. audioMessage is shown if not empty. */
    MainWindow (juce::String name, AudioEngine&, const juce::String& audioMessage = {});

    void closeButtonPressed() override;

private:
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MainWindow)
};
}
