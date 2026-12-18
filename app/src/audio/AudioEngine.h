#pragma once

#include "audio/Sequencer.h"

#include <juce_audio_devices/juce_audio_devices.h>

#include <memory>

namespace riffapp
{
// Connects the Sequencer to the audio device. Opens nothing before initialise().
class AudioEngine : public juce::AudioIODeviceCallback
{
public:
    // Tests pass a device manager that knows no real devices.
    explicit AudioEngine (std::unique_ptr<juce::AudioDeviceManager> = std::make_unique<juce::AudioDeviceManager>());
    ~AudioEngine() override;

    juce::String initialise (const juce::String& savedStateXml);   // empty = ok, otherwise a message for the user
    void shutdown();
    bool hasDevice() const;
    juce::String stateXml() const;                                 // empty while the user has chosen nothing
    juce::AudioDeviceManager& deviceManager();
    Sequencer& sequencer();

    void prepareBlock (double sampleRate, int maxBlock);            // called from the device callback and from tests
    void renderBlock (float* const* outputs, int numChannels, int numSamples);

    void audioDeviceIOCallbackWithContext (const float* const* inputs, int numInputs, float* const* outputs, int numOutputs,
                                           int numSamples, const juce::AudioIODeviceCallbackContext&) override;
    void audioDeviceAboutToStart (juce::AudioIODevice*) override;
    void audioDeviceStopped() override;

private:
    Sequencer sequencer_;
    std::unique_ptr<juce::AudioDeviceManager> manager_;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AudioEngine)
};
} // namespace riffapp
