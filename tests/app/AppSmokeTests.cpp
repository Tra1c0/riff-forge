#include "MainWindow.h"
#include "support/AudioTestUtils.h"
#include "support/FakeAudioDevice.h"

#include <catch2/catch_test_macros.hpp>

#include <memory>
#include <vector>

TEST_CASE ("main window can be created and shown off-screen", "[app][smoke]")
{
    juce::ScopedJuceInitialiser_GUI gui;
    riffapp::AudioEngine engine (std::make_unique<audiotest::FakeDeviceManager> (false));
    riffapp::MainWindow window ("Riff Forge", engine);
    REQUIRE (window.getName() == "Riff Forge");
    REQUIRE (window.getWidth() >= 1100);
    REQUIRE (window.getHeight() >= 700);
}

TEST_CASE ("test button starts and stops the demo riff", "[app][smoke]")
{
    juce::ScopedJuceInitialiser_GUI gui;
    riffapp::AudioEngine engine (std::make_unique<audiotest::FakeDeviceManager> (false));
    engine.prepareBlock (48000.0, 480);
    riffapp::MainWindow window ("Riff Forge", engine);
    auto* button = dynamic_cast<juce::Button*> (window.getContentComponent()->findChildWithID ("testPlay"));
    REQUIRE (button != nullptr);
    REQUIRE (button->isVisible());
    REQUIRE (window.getContentComponent()->getLocalBounds().contains (button->getBounds()));

    button->onClick();
    REQUIRE (engine.sequencer().isPlaying());
    REQUIRE (button->getButtonText() == "Stopp");
    std::vector<float> l (48000), r (48000);
    float* outputs[] = { l.data(), r.data() };
    engine.renderBlock (outputs, 2, 48000);
    REQUIRE (audiotest::rms (l) > 0.001);

    button->onClick();
    REQUIRE_FALSE (engine.sequencer().isPlaying());
    REQUIRE (button->getButtonText() == "Test abspielen");
}
