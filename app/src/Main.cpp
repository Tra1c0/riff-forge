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
        engine = std::make_unique<riffapp::AudioEngine>();
        const auto message = engine->initialise ({});
        window = std::make_unique<riffapp::MainWindow> (getApplicationName(), *engine, message);
        window->setVisible (true);
    }

    void shutdown() override
    {
        window.reset();
        engine.reset();
    }

    void systemRequestedQuit() override { quit(); }

private:
    std::unique_ptr<riffapp::AudioEngine> engine;
    std::unique_ptr<riffapp::MainWindow> window;
};

START_JUCE_APPLICATION (RiffForgeApplication)