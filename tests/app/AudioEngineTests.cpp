#include "audio/AudioEngine.h"
#include "support/AudioTestUtils.h"
#include "support/FakeAudioDevice.h"
#include "support/PerformanceFixtures.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>
#include <memory>
#include <vector>

using riffapp::AudioEngine;

namespace
{
std::unique_ptr<AudioEngine> makeEngine (bool withDevices = false)
{
    auto e = std::make_unique<AudioEngine> (std::make_unique<audiotest::FakeDeviceManager> (withDevices));
    e->sequencer().setPerformance (std::make_shared<const riff::Performance> (perftest::band()));
    e->sequencer().setLoop (true);
    return e;
}

// Renders into channels that start out filled with 9.
std::vector<std::vector<float>> render (AudioEngine& e, int channels, int numSamples)
{
    std::vector<std::vector<float>> data ((std::size_t) channels, std::vector<float> ((std::size_t) numSamples, 9.0f));
    std::vector<float*> pointers;
    for (auto& c : data)
        pointers.push_back (c.data());
    e.renderBlock (pointers.data(), channels, numSamples);
    return data;
}

bool silent (const std::vector<float>& x)
{
    return std::all_of (x.begin(), x.end(), [] (float v) { return v == 0.0f; });
}
} // namespace

TEST_CASE ("engine renders to the first two channels and silences the rest", "[app][engine]")
{
    juce::ScopedJuceInitialiser_GUI gui;
    for (const int channels : { 1, 2, 4 })
    {
        auto e = makeEngine();
        e->prepareBlock (48000.0, 480);
        e->sequencer().play();
        const auto x = render (*e, channels, 4800);
        for (int c = 0; c < channels; ++c)
        {
            INFO (channels << " channels, channel " << c);
            REQUIRE (audiotest::allFinite (x[(std::size_t) c]));
            REQUIRE (silent (x[(std::size_t) c]) == (c >= 2));
        }
    }
}

TEST_CASE ("engine accepts no channels and missing channels", "[app][engine]")
{
    juce::ScopedJuceInitialiser_GUI gui;
    auto e = makeEngine();
    e->prepareBlock (48000.0, 480);
    e->sequencer().play();
    e->renderBlock (nullptr, 0, 480);
    REQUIRE (e->sequencer().positionTicks() > 0.0);
    std::vector<float> right (480, 9.0f);
    float* outputs[] = { nullptr, right.data(), nullptr };
    e->renderBlock (outputs, 3, 480);
    REQUIRE (audiotest::rms (right) > 0.0);
    REQUIRE (audiotest::rms (right) < 1.0);
}

TEST_CASE ("sample rate change during playback keeps going", "[app][engine]")
{
    juce::ScopedJuceInitialiser_GUI gui;
    auto e = makeEngine();
    e->prepareBlock (48000.0, 480);
    e->sequencer().play();
    render (*e, 2, 36000);
    const double before = e->sequencer().positionTicks();
    e->prepareBlock (44100.0, 1024);
    const auto x = render (*e, 2, 22050);   // 0.5 s = one quarter (riff::kQuarter ticks) at 120 BPM
    REQUIRE (e->sequencer().isPlaying());
    REQUIRE (std::abs (e->sequencer().positionTicks() - (before + riff::kQuarter)) < 0.1);
    REQUIRE (audiotest::allFinite (x[0]));
    REQUIRE (audiotest::rms (x[0]) > 0.001);
}

TEST_CASE ("blocks larger than announced are rendered in full", "[app][engine]")
{
    juce::ScopedJuceInitialiser_GUI gui;
    auto a = makeEngine(), b = makeEngine();
    a->prepareBlock (48000.0, 64);
    b->prepareBlock (48000.0, 10000);
    a->sequencer().play();
    b->sequencer().play();
    const auto x = render (*a, 2, 10000), y = render (*b, 2, 10000);
    for (std::size_t i = 0; i < x[0].size(); ++i)
        REQUIRE (std::abs (x[0][i] - y[0][i]) <= 1.0e-5f);
}

TEST_CASE ("without a device the engine reports it and stays usable", "[app][engine]")
{
    juce::ScopedJuceInitialiser_GUI gui;
    for (const char* xml : { "", "not xml <<<", "<OTHER/>", "<DEVICESETUP deviceType=\"None\" audioOutputDeviceName=\"Gone\"/>" })
    {
        auto e = makeEngine();
        const auto message = e->initialise (xml);
        REQUIRE (message == juce::String::fromUTF8 ("Kein Audiogerät gefunden. Wiedergabe ist aus, Erzeugen und Export funktionieren."));
        REQUIRE_FALSE (e->hasDevice());
        e->sequencer().play();
        e->sequencer().stop();
        e->shutdown();
    }
}

TEST_CASE ("engine opens the default device, drives it and restores a saved one", "[app][engine]")
{
    juce::ScopedJuceInitialiser_GUI gui;
    juce::String saved;
    {
        auto e = makeEngine (true);
        REQUIRE (e->initialise ("not xml <<<") == "");
        REQUIRE (e->hasDevice());
        auto* device = dynamic_cast<audiotest::FakeDevice*> (e->deviceManager().getCurrentAudioDevice());
        REQUIRE (device != nullptr);
        REQUIRE (device->getName() == "Fake A");

        std::array<float, 480> l {}, r {};
        float* outputs[] = { l.data(), r.data() };
        device->pull (outputs, 480);
        REQUIRE (audiotest::rms (l) == 0.0);
        e->sequencer().play();
        for (int i = 0; i < 10; ++i)
            device->pull (outputs, 480);
        REQUIRE (audiotest::rms (l) > 0.0);
        REQUIRE (l == r);

        auto setup = e->deviceManager().getAudioDeviceSetup();
        setup.outputDeviceName = "Fake B";
        setup.sampleRate = 44100.0;
        REQUIRE (e->deviceManager().setAudioDeviceSetup (setup, true) == "");
        saved = e->stateXml();
        REQUIRE (saved.contains ("Fake B"));
    }
    auto e = makeEngine (true);
    REQUIRE (e->initialise (saved) == "");
    REQUIRE (e->deviceManager().getCurrentAudioDevice()->getName() == "Fake B");
    REQUIRE (e->deviceManager().getCurrentAudioDevice()->getCurrentSampleRate() == 44100.0);

    auto f = makeEngine (true);
    REQUIRE (f->initialise (saved.replace ("Fake B", "Gone")) == "");
    REQUIRE (f->deviceManager().getCurrentAudioDevice()->getName() == "Fake A");
    f->shutdown();
    REQUIRE_FALSE (f->hasDevice());
}
