#include "audio/StringVoice.h"
#include "support/AudioTestUtils.h"

#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <span>
#include <vector>

namespace
{
constexpr double kLowestHz = 30.0;

double midiToHz (int midi) { return 440.0 * std::pow (2.0, (midi - 69) / 12.0); }

std::vector<float> render (riffapp::StringVoice& v, double seconds, double sr)
{
    std::vector<float> out ((std::size_t) std::lround (seconds * sr));
    for (auto& s : out)
        s = v.tick();
    return out;
}

std::span<const float> window (const std::vector<float>& x, double fromS, double toS, double sr)
{
    const auto a = (std::size_t) std::lround (fromS * sr);
    const auto b = (std::size_t) std::lround (toS * sr);
    return std::span<const float> (x).subspan (a, b - a);
}

std::vector<float> pluck (double hz, bool palmMute, bool dead, double seconds, double sr = 48000.0,
                          std::uint64_t seed = 1, float velocity = 0.8f)
{
    riffapp::StringVoice v;
    v.prepare (sr, kLowestHz);
    v.noteOn (hz, velocity, palmMute, dead, seed);
    return render (v, seconds, sr);
}
} // namespace

TEST_CASE ("string voice is tuned within 5 cents", "[app][string]")
{
    for (const double sr : { 44100.0, 48000.0 })
    {
        for (const int midi : { 30, 40, 52, 64, 76 })
        {
            const double hz = midiToHz (midi);
            const auto x = pluck (hz, false, false, 1.1, sr);
            const double est = audiotest::estimateFrequency (window (x, 0.1, 1.1, sr), sr, hz);
            const double cents = 1200.0 * std::log2 (est / hz);
            INFO ("sr " << sr << " midi " << midi << " est " << est << " cents " << cents);
            REQUIRE (std::abs (cents) <= 5.0);
        }
    }
}

TEST_CASE ("palm mute is much shorter than an open note", "[app][string]")
{
    const double sr = 48000.0;
    const double hz = midiToHz (40);
    const auto open = pluck (hz, false, false, 0.5, sr);
    const auto pm = pluck (hz, true, false, 0.5, sr);
    REQUIRE (audiotest::rms (window (pm, 0.3, 0.4, sr)) < 0.1 * audiotest::rms (window (open, 0.3, 0.4, sr)));
}

TEST_CASE ("open note still rings after one second", "[app][string]")
{
    const double sr = 48000.0;
    const auto x = pluck (midiToHz (52), false, false, 1.1, sr);
    REQUIRE (audiotest::rms (window (x, 1.0, 1.1, sr)) > 0.05 * audiotest::rms (window (x, 0.0, 0.1, sr)));
}

TEST_CASE ("note off damps the string within 200 ms", "[app][string]")
{
    const double sr = 48000.0;
    riffapp::StringVoice v;
    v.prepare (sr, kLowestHz);
    v.noteOn (midiToHz (45), 0.8f, false, false, 7);
    const auto before = render (v, 0.5, sr);
    v.noteOff();
    const auto after = render (v, 0.3, sr);
    REQUIRE (audiotest::rms (window (after, 0.2, 0.3, sr)) < 0.01 * audiotest::rms (window (before, 0.4, 0.5, sr)));
}

TEST_CASE ("dead note is gone after 150 ms", "[app][string]")
{
    const double sr = 48000.0;
    const auto x = pluck (midiToHz (40), false, true, 0.3, sr);
    REQUIRE (audiotest::rms (window (x, 0.15, 0.25, sr)) < 0.01 * audiotest::rms (window (x, 0.0, 0.05, sr)));
}

TEST_CASE ("same noise seed gives identical samples, another seed does not", "[app][string]")
{
    const double hz = midiToHz (50);
    const auto a = pluck (hz, false, false, 0.5, 48000.0, 11);
    const auto b = pluck (hz, false, false, 0.5, 48000.0, 11);
    const auto c = pluck (hz, false, false, 0.5, 48000.0, 12);
    REQUIRE (a == b);
    REQUIRE (a != c);
}

TEST_CASE ("string output stays finite and bounded over 5 s", "[app][string]")
{
    const double sr = 44100.0;
    for (const int midi : { 28, 40, 64, 88 })
    {
        for (const bool pm : { false, true })
        {
            const auto x = pluck (midiToHz (midi), pm, false, 5.0, sr, 3, 1.0f);
            REQUIRE (audiotest::allFinite (x));
            for (const float s : x)
                REQUIRE (std::abs (s) <= 2.0f);
        }
    }
}

TEST_CASE ("voice becomes inactive and silent within 1 s after note off", "[app][string]")
{
    const double sr = 48000.0;
    riffapp::StringVoice v;
    v.prepare (sr, kLowestHz);
    REQUIRE_FALSE (v.active());
    REQUIRE (v.tick() == 0.0f);
    v.noteOn (midiToHz (40), 1.0f, false, false, 5);
    REQUIRE (v.active());
    render (v, 0.2, sr);
    v.noteOff();
    render (v, 1.0, sr);
    REQUIRE_FALSE (v.active());
    for (int i = 0; i < 1000; ++i)
        REQUIRE (v.tick() == 0.0f);
}

TEST_CASE ("note on while a note sounds replaces it without NaN", "[app][string]")
{
    const double sr = 48000.0;
    riffapp::StringVoice v;
    v.prepare (sr, kLowestHz);
    std::vector<float> all;
    for (int k = 0; k < 20; ++k)
    {
        v.noteOn (midiToHz (40 + k), 0.9f, k % 2 == 1, k % 5 == 4, (std::uint64_t) k + 1);
        const auto part = render (v, 0.01 + 0.003 * k, sr);
        all.insert (all.end(), part.begin(), part.end());
    }
    REQUIRE (audiotest::allFinite (all));
    REQUIRE (audiotest::rms (all) > 0.0);
}

TEST_CASE ("frequencies below the prepared lowest note are clamped safely", "[app][string]")
{
    const double sr = 48000.0;
    riffapp::StringVoice v;
    v.prepare (sr, 60.0);
    v.noteOn (20.0, 1.0f, false, false, 1);
    const auto x = render (v, 0.5, sr);
    REQUIRE (audiotest::allFinite (x));
}
