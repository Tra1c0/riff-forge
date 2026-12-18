#include "MainWindow.h"

namespace riffapp
{
MainWindow::MainWindow (juce::String name)
    : juce::DocumentWindow (name,
                            juce::Colours::darkgrey,
                            juce::DocumentWindow::allButtons)
{
    setUsingNativeTitleBar (true);
    setResizable (true, false);
    setResizeLimits (1100, 700, 32768, 32768);
    centreWithSize (1280, 800);
}

void MainWindow::closeButtonPressed()
{
    juce::JUCEApplication::getInstance()->systemRequestedQuit();
}
}