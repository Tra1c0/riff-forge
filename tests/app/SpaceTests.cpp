#include "audio/Space.h"
#include "support/AudioTestUtils.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cmath>
#include <span>
#include <vector>

namespace
{
constexpr double kSr = 48000.0;

std::vector<float> impulseResponse (riffapp::Space& s, double seconds)
{
    std::vector<float> x ((std::size_t) std::lround (seconds * kSr), 0.0f);
    x[0] = 1.0f;
    for (std::size_t i = 0; i < x.size(); i += 256)
        s.process (x.data() + i, (int) std::min<std::size_t> (256, x.size() - i));
    return x;
}
} // namespace

TEST_CASE ("space without amount passes the signal unchanged", "[app][space]")
{
    riffapp::Space s;
    s.prepare (kSr);
    s.set (0.0f, true, 120.0);
    const auto x = impulseResponse (s, 0.5);
    CHECK (std::abs (x[0] - 1.0f) < 1.0e-4f);
    CHECK (audiotest::rms (std::span<const float> (x).subspan (1)) < 1.0e-4);
}

TEST_CASE ("clean space repeats on the dotted eighth and decays", "[app][space]")
{
    riffapp::Space s;
    s.prepare (kSr);
    s.set (1.0f, true, 120.0);
    const auto x = impulseResponse (s, 4.0);
    const auto echo = (std::size_t) std::lround (0.375 * kSr);  // dotted eighth at 120 BPM
    CHECK (std::abs (x[echo]) > 0.1f);
    CHECK (std::abs (x[echo]) > 10.0f * std::abs (x[echo - 200]));
    CHECK (audiotest::allFinite (x));
    CHECK (audiotest::rms (std::span<const float> (x).subspan ((std::size_t) (3.5 * kSr))) < 1.0e-3);
}

TEST_CASE ("distorted voice gets much less room than the clean one", "[app][space]")
{
    riffapp::Space clean, drive;
    clean.prepare (kSr);
    drive.prepare (kSr);
    clean.set (1.0f, true, 120.0);
    drive.set (1.0f, false, 120.0);
    const auto c = impulseResponse (clean, 1.0), d = impulseResponse (drive, 1.0);
    const auto tail = [] (const std::vector<float>& v) { return audiotest::rms (std::span<const float> (v).subspan (100)); };
    CHECK (tail (d) > 0.0);
    CHECK (tail (d) < tail (c) / 2.0);
}

TEST_CASE ("space reset is silent at once", "[app][space]")
{
    riffapp::Space s;
    s.prepare (kSr);
    s.set (1.0f, true, 100.0);
    impulseResponse (s, 0.2);
    s.reset();
    std::vector<float> z (48000, 0.0f);
    s.process (z.data(), (int) z.size());
    CHECK (std::all_of (z.begin(), z.end(), [] (float v) { return v == 0.0f; }));
}
