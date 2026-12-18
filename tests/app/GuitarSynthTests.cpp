#include "audio/GuitarSynth.h"
#include "support/AudioTestUtils.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cmath>
#include <span>
#include <vector>

namespace
{
constexpr double kSr = 48000.0;

std::vector<float> renderSeconds (riffapp::GuitarSynth& g, double seconds, int block = 256)
{
    std::vector<float> out ((std::size_t) std::lround (seconds * kSr));
    for (std::size_t i = 0; i < out.size(); i += (std::size_t) block)
        g.render (out.data() + i, (int) std::min<std::size_t> ((std::size_t) block, out.size() - i));
    return out;
}

std::span<const float> window (const std::vector<float>& x, double fromS, double toS)
{
    const auto a = (std::size_t) std::lround (fromS * kSr);
    const auto b = (std::size_t) std::lround (toS * kSr);
    return std::span<const float> (x).subspan (a, b - a);
}

std::vector<float> riff (const riffapp::GuitarSound& sound, int block)
{
    riffapp::GuitarSynth g;
    g.prepare (kSr, 6);
    g.setSound (sound);
    g.resetNoise();
    std::vector<float> out;
    for (int k = 0; k < 6; ++k)
    {
        g.noteOn (k % 3, 40 + k, 100, k % 2 == 0, false);
        const auto part = renderSeconds (g, 0.11, block);
        out.insert (out.end(), part.begin(), part.end());
        g.noteOff (k % 3);
    }
    const auto tail = renderSeconds (g, 0.2, block);
    out.insert (out.end(), tail.begin(), tail.end());
    return out;
}
} // namespace

TEST_CASE ("guitar without notes is exactly silent", "[app][guitar]")
{
    riffapp::GuitarSynth g;
    g.prepare (kSr, 6);
    const auto x = renderSeconds (g, 0.5);
    REQUIRE (std::all_of (x.begin(), x.end(), [] (float s) { return s == 0.0f; }));
}

TEST_CASE ("a note on string 0 is audible after 50 ms", "[app][guitar]")
{
    riffapp::GuitarSynth g;
    g.prepare (kSr, 6);
    g.noteOn (0, 40, 100, false, false);
    const auto x = renderSeconds (g, 0.15);
    REQUIRE (audiotest::rms (window (x, 0.05, 0.15)) > 0.01);
}

TEST_CASE ("eight strings at full velocity stay within -1..1 and finite", "[app][guitar]")
{
    riffapp::GuitarSynth g;
    g.prepare (kSr, 8);
    g.setSound ({ 1.0f, 1.0f, 1.0f });
    for (int s = 0; s < 8; ++s)
        g.noteOn (s, 30 + 5 * s, 127, false, false);
    const auto x = renderSeconds (g, 2.0);
    REQUIRE (audiotest::allFinite (x));
    for (const float s : x)
        REQUIRE (std::abs (s) <= 1.0f);
}

TEST_CASE ("drive changes the output", "[app][guitar]")
{
    const auto clean = riff ({ 0.0f, 0.5f, 0.8f }, 256);
    const auto dirty = riff ({ 1.0f, 0.5f, 0.8f }, 256);
    REQUIRE (clean != dirty);
}

TEST_CASE ("all off fades out within 300 ms", "[app][guitar]")
{
    riffapp::GuitarSynth g;
    g.prepare (kSr, 7);
    for (int s = 0; s < 7; ++s)
        g.noteOn (s, 35 + 5 * s, 120, false, false);
    renderSeconds (g, 0.5);
    g.allOff();
    const auto x = renderSeconds (g, 0.4);
    REQUIRE (audiotest::rms (window (x, 0.3, 0.4)) < 0.001);
}

TEST_CASE ("two runs after resetNoise are bit identical", "[app][guitar]")
{
    riffapp::GuitarSynth g;
    g.prepare (kSr, 6);
    g.resetNoise();
    g.noteOn (1, 45, 90, false, false);
    const auto a = renderSeconds (g, 0.3);
    g.allOff();
    renderSeconds (g, 1.0);

    riffapp::GuitarSynth h;
    h.prepare (kSr, 6);
    h.resetNoise();
    h.noteOn (1, 45, 90, false, false);
    const auto b = renderSeconds (h, 0.3);
    REQUIRE (a == b);

    // Same object: after resetNoise the next note uses seed 1 again.
    riffapp::GuitarSynth k;
    k.prepare (kSr, 6);
    k.noteOn (2, 50, 90, false, false);
    k.noteOn (3, 52, 90, false, false);
    k.allOff();
    renderSeconds (k, 1.5);
    k.resetNoise();
    k.noteOn (2, 50, 90, false, false);
    const auto c = renderSeconds (k, 0.3);

    riffapp::GuitarSynth m;
    m.prepare (kSr, 6);
    m.noteOn (2, 50, 90, false, false);
    const auto d = renderSeconds (m, 0.3);
    REQUIRE (audiotest::rms (window (c, 0.1, 0.3)) > 0.0);
    // The distortion filters and oversampler of k carry no state once silent,
    // so the restarted note matches a fresh synth closely.
    double maxDiff = 0.0;
    for (std::size_t i = 0; i < c.size(); ++i)
        maxDiff = std::max (maxDiff, (double) std::abs (c[i] - d[i]));
    REQUIRE (maxDiff < 1.0e-4);
}

TEST_CASE ("note on for a string beyond the instrument is ignored", "[app][guitar]")
{
    riffapp::GuitarSynth g;
    g.prepare (kSr, 6);
    g.noteOn (7, 50, 127, false, false);
    g.noteOn (-1, 50, 127, false, false);
    g.noteOn (6, 50, 127, false, false);
    const auto x = renderSeconds (g, 0.2);
    REQUIRE (std::all_of (x.begin(), x.end(), [] (float s) { return s == 0.0f; }));
}

TEST_CASE ("output does not depend on the block size", "[app][guitar]")
{
    const riffapp::GuitarSound sound { 0.6f, 0.5f, 0.8f };
    const auto ref = riff (sound, 1);
    for (const int block : { 64, 480 })
    {
        const auto x = riff (sound, block);
        REQUIRE (x.size() == ref.size());
        double maxDiff = 0.0;
        for (std::size_t i = 0; i < x.size(); ++i)
            maxDiff = std::max (maxDiff, (double) std::abs (x[i] - ref[i]));
        INFO ("block " << block << " max diff " << maxDiff);
        REQUIRE (maxDiff <= 1.0e-5);
    }
}

TEST_CASE ("clean voice sounds different, stays bounded and is about as loud", "[app][guitar]")
{
    riffapp::GuitarSound clean { 0.6f, 0.5f, 0.8f, true };
    const auto c = riff (clean, 256);
    const auto d = riff ({ 0.6f, 0.5f, 0.8f }, 256);
    REQUIRE (c.size() == d.size());
    CHECK (audiotest::allFinite (c));
    CHECK (std::all_of (c.begin(), c.end(), [] (float s) { return s >= -1.0f && s <= 1.0f; }));
    CHECK (c != d);
    // Clean is quieter by nature; within 12 dB the switch does not make the player reach for the volume.
    const double rc = audiotest::rms (c), rd = audiotest::rms (d);
    UNSCOPED_INFO ("rms clean " << rc << ", distorted " << rd);
    CHECK (rc > rd / 4.0);
    CHECK (rc < rd * 2.0);
}

TEST_CASE ("a harmonic is in tune and rings", "[app][guitar]")
{
    riffapp::GuitarSynth g;
    g.prepare (kSr, 6);
    g.setSound ({ 0.0f, 0.5f, 0.8f, true });
    g.noteOn (0, 52, 100, false, false, true);
    const auto x = renderSeconds (g, 1.2);
    const double hz = 440.0 * std::pow (2.0, (52 - 69) / 12.0);
    const double f = audiotest::estimateFrequency (window (x, 0.2, 0.6), kSr, hz);
    CHECK (std::abs (1200.0 * std::log2 (f / hz)) < 5.0);
    CHECK (audiotest::rms (window (x, 1.0, 1.2)) > 0.01);
}
