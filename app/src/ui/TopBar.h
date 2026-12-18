#pragma once

#include "audio/AudioEngine.h"
#include "state/Session.h"
#include "state/Settings.h"
#include "ui/Widgets.h"

namespace riffapp
{
/** Levels and guitar sound of the settings to the sequencer. */
void applySound (const AppSettings&, Sequencer&);

/** Two rows: what is generated; generating and playback. */
class TopBar : public juce::Component
{
public:
    TopBar (Session&, AudioEngine&, AppSettings&);

    // Steps that may have to ask the user first; the owner decides.
    std::function<void (const std::string& presetId)> onSelectPreset;
    std::function<void (riff::Mode)> onMode;
    std::function<void (std::uint64_t rhythm, std::uint64_t pitch)> onSeeds;
    std::function<void()> onRegenerate, onOpen, onImport, onSave, onSaveAs, onAudioSettings;

    /** Takes over the state of the session and of the sequencer. */
    void refresh();
    void refreshTransport();
    /** Takes over the master level from the settings. */
    void refreshLevels();
    void togglePlay();

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;

private:
    void layoutRows();
    void commitSeeds();
    void commitBpm();

    Session& session_;
    AudioEngine& engine_;
    AppSettings& settings_;

    TextLabel presetLabel_, modeLabel_, seedRhythmLabel_, seedPitchLabel_, bpmLabel_;
    juce::ComboBox preset_;
    std::vector<std::string> presetIds_;
    AppButton modeRhythm_, modePitch_, modeCoupled_;
    Field seedRhythm_, seedPitch_, bpm_;
    AppButton open_, import_, save_, audio_;
    AppButton regenerate_, lockRhythm_, lockPitch_, rewind_, play_, loop_, metronome_;
    AppSlider volume_;
    juce::Rectangle<int> modeFrame_, volumeIcon_;
};
}
