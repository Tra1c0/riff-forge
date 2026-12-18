#include "MainWindow.h"

namespace riffapp
{
MainWindow::MainWindow (juce::String name, Session& session, AudioEngine& engine, AppSettings& settings, const juce::String& message)
    : juce::DocumentWindow (name, Style {}.background, juce::DocumentWindow::allButtons)
{
    setUsingNativeTitleBar (true);
    setContentOwned (new MainComponent (session, engine, settings), false);
    if (message.isNotEmpty())
        content().showMessage (message, true);
    setResizable (true, false);
    setResizeLimits (1100, 700, 32768, 32768);
    centreWithSize (1280, 800);
    if (settings.windowState.isNotEmpty())
        restoreWindowStateFromString (settings.windowState);
}

void MainWindow::closeButtonPressed()
{
    juce::JUCEApplication::getInstance()->systemRequestedQuit();
}
}
