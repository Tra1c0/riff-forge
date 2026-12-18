#include "MainWindow.h"
#include "state/Startup.h"

#include <memory>

class RiffForgeApplication : public juce::JUCEApplication
{
public:
    const juce::String getApplicationName() override { return "Riff Forge"; }
    const juce::String getApplicationVersion() override { return "0.1.0"; }
    bool moreThanOneInstanceAllowed() override { return true; }

    void initialise (const juce::String&) override
    {
        juce::LookAndFeel::setDefaultLookAndFeel (&look);
        riffapp::installGermanJuceTexts();
        settings = riffapp::loadSettings (riffapp::defaultSettingsFile());

        // Six digits: easy to read and to type again.
        session = std::make_unique<riffapp::Session> (
            [next = static_cast<std::uint64_t> (juce::Time::currentTimeMillis() % 900000 + 100000)]() mutable { return next++; });
        const auto message = riffapp::startSession (*session, riffapp::presetsFolder(), settings);

        engine = std::make_unique<riffapp::AudioEngine>();
        engine->initialise (settings.audioStateXml);
        window = std::make_unique<riffapp::MainWindow> (getApplicationName(), *session, *engine, settings, message);
        window->setVisible (true);
    }

    void shutdown() override
    {
        if (window != nullptr)
        {
            settings.windowState = window->getWindowStateAsString();
            if (const auto state = engine->stateXml(); state.isNotEmpty())
                settings.audioStateXml = state;
            riffapp::saveSettings (settings, riffapp::defaultSettingsFile());
        }
        window.reset();
        engine.reset();
        session.reset();
        juce::LookAndFeel::setDefaultLookAndFeel (nullptr);
    }

    void systemRequestedQuit() override
    {
        if (window != nullptr)
            window->content().requestQuit ([] { quit(); });
        else
            quit();
    }

private:
    riffapp::Look look;
    riffapp::AppSettings settings;
    std::unique_ptr<riffapp::Session> session;
    std::unique_ptr<riffapp::AudioEngine> engine;
    std::unique_ptr<riffapp::MainWindow> window;
};

START_JUCE_APPLICATION (RiffForgeApplication)
