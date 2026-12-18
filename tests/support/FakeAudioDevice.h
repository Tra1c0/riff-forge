#pragma once

#include <juce_audio_devices/juce_audio_devices.h>

#include <memory>

namespace audiotest
{
// Device that never makes a sound: the test drives the callback by hand.
class FakeDevice : public juce::AudioIODevice
{
public:
    explicit FakeDevice (const juce::String& name) : juce::AudioIODevice (name, "Fake") {}

    juce::StringArray getOutputChannelNames() override { return { "L", "R" }; }
    juce::StringArray getInputChannelNames() override { return {}; }
    juce::Array<double> getAvailableSampleRates() override { return { 44100.0, 48000.0 }; }
    juce::Array<int> getAvailableBufferSizes() override { return { 480 }; }
    int getDefaultBufferSize() override { return 480; }
    juce::String open (const juce::BigInteger&, const juce::BigInteger& outputs, double sampleRate, int) override
    {
        outputs_ = outputs;
        sampleRate_ = sampleRate > 0.0 ? sampleRate : 48000.0;
        open_ = true;
        return {};
    }
    void close() override { stop(); open_ = false; }
    bool isOpen() override { return open_; }
    void start (juce::AudioIODeviceCallback* callback) override
    {
        callback_ = callback;
        if (callback_ != nullptr)
            callback_->audioDeviceAboutToStart (this);
    }
    void stop() override
    {
        if (auto* callback = std::exchange (callback_, nullptr))
            callback->audioDeviceStopped();
    }
    bool isPlaying() override { return callback_ != nullptr; }
    juce::String getLastError() override { return {}; }
    int getCurrentBufferSizeSamples() override { return 480; }
    double getCurrentSampleRate() override { return sampleRate_; }
    int getCurrentBitDepth() override { return 16; }
    juce::BigInteger getActiveOutputChannels() const override { return outputs_; }
    juce::BigInteger getActiveInputChannels() const override { return {}; }
    int getOutputLatencyInSamples() override { return 0; }
    int getInputLatencyInSamples() override { return 0; }

    void pull (float* const* outputs, int numSamples)
    {
        if (callback_ != nullptr)
            callback_->audioDeviceIOCallbackWithContext (nullptr, 0, outputs, 2, numSamples, {});
    }

private:
    juce::AudioIODeviceCallback* callback_ = nullptr;
    juce::BigInteger outputs_;
    double sampleRate_ = 48000.0;
    bool open_ = false;
};

class FakeDeviceType : public juce::AudioIODeviceType
{
public:
    FakeDeviceType() : juce::AudioIODeviceType ("Fake") {}
    void scanForDevices() override {}
    juce::StringArray getDeviceNames (bool) const override { return { "Fake A", "Fake B" }; }
    int getDefaultDeviceIndex (bool) const override { return 0; }
    int getIndexOfDevice (juce::AudioIODevice* d, bool) const override
    {
        return d != nullptr ? getDeviceNames (false).indexOf (d->getName()) : -1;
    }
    bool hasSeparateInputsAndOutputs() const override { return true; }
    juce::AudioIODevice* createDevice (const juce::String& output, const juce::String&) override
    {
        return output.isNotEmpty() ? new FakeDevice (output) : nullptr;
    }
};

// Never knows a real device, so no test can open one.
class FakeDeviceManager : public juce::AudioDeviceManager
{
public:
    explicit FakeDeviceManager (bool withDevices) : withDevices_ (withDevices) {}
    void createAudioDeviceTypes (juce::OwnedArray<juce::AudioIODeviceType>& types) override
    {
        if (withDevices_)
            types.add (new FakeDeviceType());
    }

private:
    bool withDevices_;
};
} // namespace audiotest
