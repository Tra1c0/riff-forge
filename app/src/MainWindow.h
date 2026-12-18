#pragma once

#include "ui/MainComponent.h"

namespace riffapp
{
/** Top-level window: native title bar, resizable. */
class MainWindow : public juce::DocumentWindow
{
public:
    /** Session, engine and settings must outlive the window. message is shown in the hint line if not empty. */
    MainWindow (juce::String name, Session&, AudioEngine&, AppSettings&, const juce::String& message);

    MainComponent& content() { return *static_cast<MainComponent*> (getContentComponent()); }
    void closeButtonPressed() override;

private:
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MainWindow)
};
}
