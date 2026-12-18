#include "state/Settings.h"

#include <juce_data_structures/juce_data_structures.h>

namespace riffapp
{
namespace
{
juce::PropertiesFile::Options options()
{
    juce::PropertiesFile::Options o;
    o.storageFormat = juce::PropertiesFile::storeAsXML;
    o.millisecondsBeforeSaving = -1;        // written only by save()
    return o;
}

float level (const juce::PropertiesFile& p, const char* key, float fallback)
{
    const auto text = p.getValue (key);
    if (text.isEmpty() || ! text.containsOnly ("0123456789.-+eE"))
        return fallback;
    return juce::jlimit (0.0f, 1.0f, text.getFloatValue());
}
}

AppSettings loadSettings (const juce::File& file)
{
    AppSettings s;
    if (! file.existsAsFile())
        return s;
    const juce::PropertiesFile p (file, options());
    if (! p.isValidFile())
        return s;
    s.audioStateXml = p.getValue ("audioStateXml");
    s.lastPreset = p.getValue ("lastPreset");
    s.lastFolder = p.getValue ("lastFolder");
    s.windowState = p.getValue ("windowState");
    s.profilePath = p.getValue ("profilePath");
    s.guitarLevel = level (p, "guitarLevel", s.guitarLevel);
    s.drumLevel = level (p, "drumLevel", s.drumLevel);
    s.clickLevel = level (p, "clickLevel", s.clickLevel);
    s.masterLevel = level (p, "masterLevel", s.masterLevel);
    s.drive = level (p, "drive", s.drive);
    s.tone = level (p, "tone", s.tone);
    s.space = level (p, "space", s.space);
    s.toneMode = juce::jlimit (0, 2, p.getIntValue ("toneMode", s.toneMode));
    s.metronome = p.getBoolValue ("metronome", s.metronome);
    s.loop = p.getBoolValue ("loop", s.loop);
    return s;
}

bool saveSettings (const AppSettings& s, const juce::File& file)
{
    if (! file.getParentDirectory().createDirectory())
        return false;
    juce::PropertiesFile p (file, options());
    p.setValue ("audioStateXml", s.audioStateXml);
    p.setValue ("lastPreset", s.lastPreset);
    p.setValue ("lastFolder", s.lastFolder);
    p.setValue ("windowState", s.windowState);
    p.setValue ("profilePath", s.profilePath);
    p.setValue ("guitarLevel", static_cast<double> (s.guitarLevel));
    p.setValue ("drumLevel", static_cast<double> (s.drumLevel));
    p.setValue ("clickLevel", static_cast<double> (s.clickLevel));
    p.setValue ("masterLevel", static_cast<double> (s.masterLevel));
    p.setValue ("drive", static_cast<double> (s.drive));
    p.setValue ("tone", static_cast<double> (s.tone));
    p.setValue ("space", static_cast<double> (s.space));
    p.setValue ("toneMode", juce::jlimit (0, 2, s.toneMode));
    p.setValue ("metronome", s.metronome);
    p.setValue ("loop", s.loop);
    return p.save();
}

juce::File defaultSettingsFile()
{
    return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
        .getChildFile ("riff-forge")
        .getChildFile ("settings.xml");
}

juce::File defaultProfileFile()
{
    return juce::File::getCurrentWorkingDirectory().getChildFile ("privat").getChildFile ("profile").getChildFile ("profil.json");
}

juce::File profileFile (const AppSettings& s)
{
    return juce::File::isAbsolutePath (s.profilePath) ? juce::File (s.profilePath) : defaultProfileFile();
}
}
