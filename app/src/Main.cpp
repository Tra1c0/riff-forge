#include "MainWindow.h"

#include <memory>

class RiffForgeApplication : public juce::JUCEApplication
{
public:
    const juce::String getApplicationName() override { return "Riff Forge"; }
    const juce::String getApplicationVersion() override { return "0.1.0"; }
    bool moreThanOneInstanceAllowed() override { return true; }

    void initialise (const juce::String&) override
    {
        window = std::make_unique<riffapp::MainWindow> (getApplicationName());
        window->setVisible (true);
    }

    void shutdown() override { window.reset(); }

    void systemRequestedQuit() override { quit(); }

private:
    std::unique_ptr<riffapp::MainWindow> window;
};

START_JUCE_APPLICATION (RiffForgeApplication)