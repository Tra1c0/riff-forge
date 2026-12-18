#include "audio/DrumSynth.h"
#include "support/AudioTestUtils.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cmath>
#include <span>
#include <vector>

namespace
{
constexpr double kSr = 48000.0;

enum class Out { Drums, Click };

std::vector<float> renderSeconds (riffapp::DrumSynth& d, Out which, double seconds, int block = 256)
{
    std::vector<float> out ((std::size_t) std::lround (seconds * kSr));
    for (std::size_t i = 0; i < out.size(); i += (std::size_t) block)
    {
        const int n = (int) std::min<std::size_t> ((std::size_t) block, out.size() - i);
        if (which == Out::Drums)
            d.renderDrums (out.data() + i, n);
        else
            d.renderClick (out.data() + i, n);
    }
    return out;
}

std::span<const float> window (const std::vector<float>& x, double fromS, double toS)
{
    const auto a = (std::size_t) std::lround (fromS * kSr);
    const auto b = (std::size_t) std::lround (toS * kSr);
    return std::span<const float> (x).subspan (a, b - a);
}

std::vector<float> hit (riff::DrumVoice v, int velocity, double seconds)
{
    riffapp::DrumSynth d;
    d.prepare (kSr);
    d.trigger (v, velocity);
    return renderSeconds (d, Out::Drums, seconds);
}

std::vector<float> click (bool accent, double seconds)
{
    riffapp::DrumSynth d;
    d.prepare (kSr);
    d.triggerClick (accent);
    return renderSeconds (d, Out::Click, seconds);
}

int zeroCrossings (std::span<const float> x)
{
    int n = 0;
    for (std::size_t i = 1; i < x.size(); ++i)
        if ((x[i - 1] < 0.0f) != (x[i] < 0.0f))
            ++n;
    return n;
}

struct VoiceCase { riff::DrumVoice voice; double decaySeconds; };
const VoiceCase kVoices[] = { { riff::DrumVoice::Kick, 0.18 },
                              { riff::DrumVoice::Snare, 0.14 },
                              { riff::DrumVoice::HatClosed, 0.04 },
                              { riff::DrumVoice::Crash, 0.9 } };
} // namespace

TEST_CASE ("drums and click are silent without a hit", "[app][drums]")
{
    riffapp::DrumSynth d;
    d.prepare (kSr);
    const auto a = renderSeconds (d, Out::Drums, 0.5);
    const auto b = renderSeconds (d, Out::Click, 0.5);
    REQUIRE (std::all_of (a.begin(), a.end(), [] (float s) { return s == 0.0f; }));
    REQUIRE (std::all_of (b.begin(), b.end(), [] (float s) { return s == 0.0f; }));
}

TEST_CASE ("each voice starts at the block start and decays below 1 % after three decay times", "[app][drums]")
{
    for (const auto& vc : kVoices)
    {
        const double d = vc.decaySeconds;
        const auto x = hit (vc.voice, 120, 3.0 * d + 0.02);
        INFO ("voice " << int (vc.voice));
        REQUIRE (x[0] != 0.0f);
        const double start = audiotest::rms (window (x, 0.0, 0.01));
        const double late = audiotest::rms (window (x, 3.0 * d, 3.0 * d + 0.01));
        REQUIRE (start > 0.0);
        REQUIRE (late < 0.01 * start);
    }
    const auto c = click (false, 0.08);
    REQUIRE (c[0] != 0.0f);
    REQUIRE (audiotest::rms (window (c, 0.06, 0.07)) < 0.01 * audiotest::rms (window (c, 0.0, 0.01)));
}

TEST_CASE ("kick settles to its low pitch", "[app][drums]")
{
    const auto x = hit (riff::DrumVoice::Kick, 120, 0.2);
    const double est = audiotest::estimateFrequency (window (x, 0.08, 0.18), kSr, 45.0);
    INFO ("kick estimate " << est);
    REQUIRE (est >= 40.0);
    REQUIRE (est <= 60.0);
}

TEST_CASE ("accented click is higher than the normal click", "[app][drums]")
{
    const auto normal = click (false, 0.02);
    const auto accent = click (true, 0.02);
    REQUIRE (zeroCrossings (accent) > zeroCrossings (normal));
}

TEST_CASE ("velocity 127 is louder than 60", "[app][drums]")
{
    for (const auto& vc : kVoices)
    {
        INFO ("voice " << int (vc.voice));
        REQUIRE (audiotest::rms (hit (vc.voice, 127, 0.1)) > audiotest::rms (hit (vc.voice, 60, 0.1)));
    }
}

TEST_CASE ("drum output is finite and within -1..1", "[app][drums]")
{
    riffapp::DrumSynth d;
    d.prepare (kSr);
    std::vector<float> all;
    for (int k = 0; k < 40; ++k)
    {
        for (const auto& vc : kVoices)
            d.trigger (vc.voice, 127);
        d.triggerClick (k % 4 == 0);
        const auto a = renderSeconds (d, Out::Drums, 0.03);
        const auto b = renderSeconds (d, Out::Click, 0.03);
        all.insert (all.end(), a.begin(), a.end());
        all.insert (all.end(), b.begin(), b.end());
    }
    REQUIRE (audiotest::allFinite (all));
    for (const float s : all)
        REQUIRE (std::abs (s) <= 1.0f);
}

TEST_CASE ("two runs after prepare are bit identical", "[app][drums]")
{
    riffapp::DrumSynth d;
    auto run = [&d]
    {
        d.prepare (kSr);
        std::vector<float> out;
        for (int k = 0; k < 8; ++k)
        {
            d.trigger (kVoices[k % 4].voice, 70 + 7 * k);
            d.triggerClick (k % 4 == 0);
            const auto a = renderSeconds (d, Out::Drums, 0.05, 100);
            const auto b = renderSeconds (d, Out::Click, 0.05, 100);
            out.insert (out.end(), a.begin(), a.end());
            out.insert (out.end(), b.begin(), b.end());
        }
        return out;
    };
    const auto first = run();
    const auto second = run();
    REQUIRE (first == second);
}
