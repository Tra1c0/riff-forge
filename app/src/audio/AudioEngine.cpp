#include "audio/AudioEngine.h"

#include <algorithm>
#include <utility>

namespace riffapp
{
AudioEngine::AudioEngine (std::unique_ptr<juce::AudioDeviceManager> manager) : manager_ (std::move (manager)) {}

AudioEngine::~AudioEngine() { shutdown(); }

juce::String AudioEngine::initialise (const juce::String& savedStateXml)
{
    const auto state = juce::parseXML (savedStateXml);             // nullptr if unusable: default device
    manager_->removeAudioCallback (this);
    manager_->initialise (0, 2, state.get(), true);
    // Registered even without a device, so one chosen later plays at once.
    manager_->addAudioCallback (this);
    if (hasDevice())
        return {};
    return juce::String::fromUTF8 ("Kein Audiogerät gefunden. Wiedergabe ist aus, Erzeugen und Export funktionieren.");
}

void AudioEngine::shutdown()
{
    manager_->removeAudioCallback (this);
    manager_->closeAudioDevice();
}

bool AudioEngine::hasDevice() const { return manager_->getCurrentAudioDevice() != nullptr; }

juce::String AudioEngine::stateXml() const
{
    const auto xml = manager_->createStateXml();
    return xml != nullptr ? xml->toString() : juce::String();
}

juce::AudioDeviceManager& AudioEngine::deviceManager() { return *manager_; }
Sequencer& AudioEngine::sequencer() { return sequencer_; }

void AudioEngine::prepareBlock (double sampleRate, int maxBlock) { sequencer_.prepare (sampleRate, maxBlock); }

void AudioEngine::renderBlock (float* const* outputs, int numChannels, int numSamples)
{
    if (outputs == nullptr)
        numChannels = 0;
    sequencer_.process (numChannels > 0 ? outputs[0] : nullptr, numChannels > 1 ? outputs[1] : nullptr, numSamples);
    for (int c = 2; c < numChannels; ++c)
        if (outputs[c] != nullptr)
            std::fill (outputs[c], outputs[c] + std::max (0, numSamples), 0.0f);
}

void AudioEngine::audioDeviceIOCallbackWithContext (const float* const*, int, float* const* outputs, int numOutputs,
                                                    int numSamples, const juce::AudioIODeviceCallbackContext&)
{
    renderBlock (outputs, numOutputs, numSamples);
}

void AudioEngine::audioDeviceAboutToStart (juce::AudioIODevice* device)
{
    prepareBlock (device->getCurrentSampleRate(), device->getCurrentBufferSizeSamples());
}

void AudioEngine::audioDeviceStopped() {}
} // namespace riffapp
