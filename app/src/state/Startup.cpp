#include "state/Startup.h"

namespace riffapp
{
juce::File presetsFolder()
{
    return juce::File::getSpecialLocation (juce::File::currentExecutableFile).getSiblingFile ("presets");
}

std::filesystem::path toPath (const juce::File& f) { return std::filesystem::path (f.getFullPathName().toWideCharPointer()); }

juce::String loadErrorText (const std::vector<riff::LoadError>& errors)
{
    if (errors.empty())
        return {};
    auto text = juce::String::fromUTF8 ("Presets konnten nicht vollständig geladen werden: ");
    text << juce::String::fromUTF8 (errors.front().path.c_str()) << " (" << juce::String::fromUTF8 (errors.front().message.c_str()) << ")";
    if (errors.size() > 1)
        text << " und " << (int) errors.size() - 1 << " weitere Fehler";
    return text << ".";
}

juce::String startSession (Session& session, const juce::File& folder, AppSettings& settings)
{
    const auto message = loadErrorText (session.loadPresets (toPath (folder)));
    const auto ids = session.presetIds();
    if (! ids.empty())
    {
        if (! session.selectPreset (settings.lastPreset.toStdString()))
            session.selectPreset (ids.front());
        settings.lastPreset = juce::String::fromUTF8 (session.preset()->id.c_str());
        session.markSaved();                    // an untouched first riff needs no question when closing
    }
    return message;
}
}
