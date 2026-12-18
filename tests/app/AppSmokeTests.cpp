#include "MainWindow.h"

#include <catch2/catch_test_macros.hpp>

TEST_CASE ("main window can be created and shown off-screen", "[app][smoke]")
{
    juce::ScopedJuceInitialiser_GUI gui;
    riffapp::MainWindow window ("Riff Forge");
    REQUIRE (window.getName() == "Riff Forge");
    REQUIRE (window.getWidth() >= 1100);
    REQUIRE (window.getHeight() >= 700);
}