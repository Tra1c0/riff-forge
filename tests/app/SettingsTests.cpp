#include "state/Settings.h"

#include <catch2/catch_test_macros.hpp>
#include <juce_events/juce_events.h>

#include <filesystem>
#include <fstream>

using namespace riffapp;

namespace
{
juce::File tempFile (const char* name)
{
    const auto dir = std::filesystem::temp_directory_path() / "riff-forge-tests" / "settings";
    std::filesystem::create_directories (dir);
    const juce::File f (juce::String (dir.string())); 
    auto file = f.getChildFile (name);
    file.deleteFile();
    return file;
}
}

TEST_CASE ("settings round trip", "[app][settings]")
{
    juce::ScopedJuceInitialiser_GUI gui;
    const auto file = tempFile ("roundtrip.xml");
    AppSettings s;
    s.audioStateXml = "<DEVICESETUP deviceType=\"Windows Audio\"/>";
    s.lastPreset = "djent";
    s.lastFolder = "C:\\Temp\\riffs";
    s.windowState = "100 100 1280 800";
    s.guitarLevel = 0.3f; s.drumLevel = 0.2f; s.clickLevel = 0.1f; s.masterLevel = 0.9f;
    s.drive = 0.25f; s.tone = 0.75f; s.metronome = true; s.loop = false;
    s.toneMode = 2; s.space = 0.8f;
    REQUIRE (saveSettings (s, file));
    const auto t = loadSettings (file);
    REQUIRE (t.audioStateXml == s.audioStateXml);
    REQUIRE (t.lastPreset == s.lastPreset);
    REQUIRE (t.lastFolder == s.lastFolder);
    REQUIRE (t.windowState == s.windowState);
    REQUIRE (t.guitarLevel == 0.3f);
    REQUIRE (t.drumLevel == 0.2f);
    REQUIRE (t.clickLevel == 0.1f);
    REQUIRE (t.masterLevel == 0.9f);
    REQUIRE (t.drive == 0.25f);
    REQUIRE (t.tone == 0.75f);
    REQUIRE (t.toneMode == 2);
    REQUIRE (t.space == 0.8f);
    REQUIRE (t.metronome);
    REQUIRE_FALSE (t.loop);
}

TEST_CASE ("missing or damaged settings give the defaults", "[app][settings]")
{
    juce::ScopedJuceInitialiser_GUI gui;
    const AppSettings d;
    const auto same = [&] (const AppSettings& s)
    {
        return s.guitarLevel == d.guitarLevel && s.drumLevel == d.drumLevel && s.clickLevel == d.clickLevel
               && s.masterLevel == d.masterLevel && s.drive == d.drive && s.tone == d.tone
               && s.toneMode == d.toneMode && s.space == d.space
               && s.metronome == d.metronome && s.loop == d.loop && s.lastPreset.isEmpty() && s.audioStateXml.isEmpty();
    };
    REQUIRE (same (loadSettings (tempFile ("gibtsnicht.xml"))));

    const auto junk = tempFile ("junk.xml");
    junk.replaceWithText ("Das ist keine Einstellungsdatei \x01\x02 <<<");
    REQUIRE (same (loadSettings (junk)));

    const auto binary = tempFile ("binary.xml");
    { std::ofstream (binary.getFullPathName().toStdString(), std::ios::binary) << std::string (300, '\xff'); }
    REQUIRE (same (loadSettings (binary)));

    const auto bad = tempFile ("badvalues.xml");
    bad.replaceWithText ("<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<PROPERTIES>\n<VALUE name=\"guitarLevel\" val=\"abc\"/>\n"
                         "<VALUE name=\"drumLevel\" val=\"7\"/>\n<VALUE name=\"tone\" val=\"-3\"/>\n</PROPERTIES>\n");
    const auto s = loadSettings (bad);
    REQUIRE (s.guitarLevel == d.guitarLevel);
    REQUIRE (s.drumLevel == 1.0f);
    REQUIRE (s.tone == 0.0f);
}

TEST_CASE ("tone mode and space have defaults and are clamped", "[app][settings]")
{
    juce::ScopedJuceInitialiser_GUI gui;
    const AppSettings d;
    REQUIRE (d.toneMode == 0);
    REQUIRE (d.space == 0.35f);
    const auto file = tempFile ("klang.xml");
    file.replaceWithText ("<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<PROPERTIES>\n<VALUE name=\"toneMode\" val=\"7\"/>\n"
                          "<VALUE name=\"space\" val=\"9\"/>\n</PROPERTIES>\n");
    auto s = loadSettings (file);
    REQUIRE (s.toneMode == 2);
    REQUIRE (s.space == 1.0f);
    file.replaceWithText ("<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<PROPERTIES>\n<VALUE name=\"toneMode\" val=\"-4\"/>\n"
                          "<VALUE name=\"space\" val=\"-1\"/>\n</PROPERTIES>\n");
    s = loadSettings (file);
    REQUIRE (s.toneMode == 0);
    REQUIRE (s.space == 0.0f);
}

TEST_CASE ("default settings file is in a riff-forge folder", "[app][settings]")
{
    const auto f = defaultSettingsFile();
    REQUIRE (f.getParentDirectory().getFileName() == "riff-forge");
}
