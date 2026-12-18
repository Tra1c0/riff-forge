// Hidden tool, run by hand: renders listening samples offline to WAV files.
//   RiffAppTests "[.samples]"
// Target folder: environment variable RIFF_SAMPLES_DIR, else <build>/samples/audio.
#include "audio/Sequencer.h"
#include "support/AudioTestUtils.h"
#include "support/GenreChecks.h"

#include <juce_audio_formats/juce_audio_formats.h>

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <memory>
#include <string>
#include <vector>

namespace
{
constexpr double kSr = 48000.0;
constexpr int kBlock = 480;

double dB (double x) { return x > 0.0 ? 20.0 * std::log10 (x) : -999.0; }

void writeWav (const juce::File& file, const std::vector<float>& left, const std::vector<float>& right)
{
    file.deleteFile();
    std::unique_ptr<juce::OutputStream> stream = file.createOutputStream();
    REQUIRE (stream != nullptr);
    const auto writer = juce::WavAudioFormat().createWriterFor (
        stream, juce::AudioFormatWriterOptions {}.withSampleRate (kSr).withNumChannels (2).withBitsPerSample (16));
    REQUIRE (writer != nullptr);
    const float* channels[] = { left.data(), right.data() };
    REQUIRE (writer->writeFromFloatArrays (channels, 2, (int) left.size()));
}
} // namespace

TEST_CASE ("render listening samples", "[.samples]")
{
    const auto fromEnv = juce::SystemStats::getEnvironmentVariable ("RIFF_SAMPLES_DIR", {});
    const auto dir = fromEnv.isNotEmpty() ? juce::File (fromEnv)
                                          : juce::File (RIFF_BUILD_DIR).getChildFile ("samples/audio");
    REQUIRE (dir.createDirectory().wasOk());

    for (const std::string id : { "thrash", "slam", "djent" })
    {
        const auto preset = riff::test::loadGenre (id);
        for (std::uint64_t seed = 1; seed <= 3; ++seed)
        {
            const auto result = riff::test::coupled (preset, seed);
            const auto perf = std::make_shared<const riff::Performance> (
                riff::buildPerformance (result.riff, preset.defaults, 2, seed));
            for (const bool drums : { false, true })
            {
                riffapp::Sequencer s;
                s.prepare (kSr, kBlock);
                s.setPerformance (perf);
                s.setTempo (perf->bpm);
                s.setLevels (0.6f, drums ? 0.6f : 0.0f, 0.0f, 0.8f);
                s.play();

                const double riffSeconds = perf->totalLength() * 60.0 / (perf->bpm * double (riff::kPpq));
                const auto blocks = (std::size_t) std::ceil ((riffSeconds + 1.0) * kSr / kBlock);
                std::vector<float> l (blocks * kBlock), r (blocks * kBlock);
                double worstBlock = 0.0;
                const auto t0 = std::chrono::steady_clock::now();
                for (std::size_t b = 0; b < blocks; ++b)
                {
                    const auto b0 = std::chrono::steady_clock::now();
                    s.process (l.data() + b * kBlock, r.data() + b * kBlock, kBlock);
                    worstBlock = std::max (worstBlock, std::chrono::duration<double> (std::chrono::steady_clock::now() - b0).count());
                }
                const double load = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count()
                                    / (double (l.size()) / kSr);

                const std::string name = id + "-seed" + std::to_string (seed) + (drums ? "-mit-drums" : "-gitarre");
                INFO (name);
                REQUIRE (audiotest::allFinite (l));
                float peak = 0.0f;
                for (const float v : l)
                    peak = std::max (peak, std::abs (v));
                const auto riffSamples = (std::size_t) (riffSeconds * kSr);
                const double level = audiotest::rms (std::span<const float> (l).first (riffSamples));
                // Longest stretch below -60 dBFS inside the riff.
                std::size_t quiet = 0, longest = 0;
                for (std::size_t i = 0; i < riffSamples; ++i)
                {
                    quiet = std::abs (l[i]) < 0.001f ? quiet + 1 : 0;
                    longest = std::max (longest, quiet);
                }
                std::printf ("%-24s %5.1f s  peak %6.2f dBFS  rms %6.2f dBFS  longest quiet %4.0f ms  load %5.2f %%  worst block %5.2f %%\n",
                             name.c_str(), riffSeconds, dB (peak), dB (level), double (longest) * 1000.0 / kSr, load * 100.0,
                             worstBlock / (kBlock / kSr) * 100.0);
                CHECK (peak < 1.0f);
                CHECK (level > 0.01);
                CHECK (audiotest::rms (std::span<const float> (l).last (1000)) < 0.001);
                writeWav (dir.getChildFile (juce::String (name) + ".wav"), l, r);
            }
        }
    }
}
