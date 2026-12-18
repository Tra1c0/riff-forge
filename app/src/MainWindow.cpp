#include "MainWindow.h"

#include "DemoData.h"

#include <riffcore/Performance.h>
#include <riffcore/RiffText.h>

#include <memory>
#include <string_view>
#include <vector>

namespace riffapp
{
namespace
{
/** Temporary content: plays the golden riff thrash-coupled-seed1. */
class TestContent : public juce::Component
{
public:
    TestContent (AudioEngine& engine, const juce::String& audioMessage) : engine_ (engine)
    {
        button_.setComponentID ("testPlay");
        button_.onClick = [this] { toggle(); };
        addAndMakeVisible (button_);

        message_.setText (audioMessage, juce::dontSendNotification);
        message_.setJustificationType (juce::Justification::centred);
        addAndMakeVisible (message_);
        showState();
    }

    void resized() override
    {
        auto area = getLocalBounds().withSizeKeepingCentre (juce::jmin (640, getWidth()), 100);
        button_.setBounds (area.removeFromTop (40).withSizeKeepingCentre (200, 40));
        message_.setBounds (area);
    }

private:
    void toggle()
    {
        auto& seq = engine_.sequencer();
        if (seq.isPlaying())
        {
            seq.stop();
        }
        else
        {
            std::vector<riff::RiffTextError> errors;
            const std::string_view text (DemoData::thrashcoupledseed1_rifftext, (std::size_t) DemoData::thrashcoupledseed1_rifftextSize);
            const auto demo = riff::parseRiffText (text, errors);
            if (! demo)
                return;
            seq.setPerformance (std::make_shared<const riff::Performance> (riff::buildPerformance (*demo, {}, 1, 1)));
            seq.setTempo (demo->bpm);
            seq.setLoop (true);
            seq.play();
        }
        showState();
    }

    void showState() { button_.setButtonText (engine_.sequencer().isPlaying() ? "Stopp" : "Test abspielen"); }

    AudioEngine& engine_;
    juce::TextButton button_;
    juce::Label message_;
};
}

MainWindow::MainWindow (juce::String name, AudioEngine& engine, const juce::String& audioMessage)
    : juce::DocumentWindow (name,
                            juce::Colours::darkgrey,
                            juce::DocumentWindow::allButtons)
{
    setUsingNativeTitleBar (true);
    setContentOwned (new TestContent (engine, audioMessage), false);
    setResizable (true, false);
    setResizeLimits (1100, 700, 32768, 32768);
    centreWithSize (1280, 800);
}

void MainWindow::closeButtonPressed()
{
    juce::JUCEApplication::getInstance()->systemRequestedQuit();
}
}
