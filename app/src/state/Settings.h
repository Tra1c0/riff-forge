#pragma once

#include <juce_core/juce_core.h>

namespace riffapp
{
/** Program settings of the user. Never holds project content. */
struct AppSettings
{
    juce::String audioStateXml;
    juce::String lastPreset;
    juce::String lastFolder;
    juce::String windowState;
    /** Style profile file (profil.json of riffimport); empty = defaultProfileFile(). Names a path only, never profile content. */
    juce::String profilePath;
    float guitarLevel = 0.8f, drumLevel = 0.6f, clickLevel = 0.5f, masterLevel = 0.8f;
    float drive = 0.6f, tone = 0.5f;
    /** Guitar voice: 0 automatic, 1 distorted, 2 clean (clamped on load). */
    int toneMode = 0;
    /** Delay and reverb amount, 0..1. */
    float space = 0.35f;
    bool metronome = false;
    bool loop = true;
};

/** Missing, unreadable or damaged file: the defaults. Levels are clamped to 0..1. */
AppSettings loadSettings (const juce::File&);
bool saveSettings (const AppSettings&, const juce::File&);
/** User application data folder, sub-folder "riff-forge", file "settings.xml". */
juce::File defaultSettingsFile();
/** <working directory>/privat/profile/profil.json, where riffimport profil writes it. */
juce::File defaultProfileFile();
/** The chosen profile file, or the default one. */
juce::File profileFile (const AppSettings&);
}
