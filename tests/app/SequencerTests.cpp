#include "audio/Sequencer.h"
#include "support/AudioTestUtils.h"
#include "support/PerformanceFixtures.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <memory>
#include <span>
#include <thread>
#include <vector>

#if defined(_MSC_VER) && defined(_DEBUG)
 #include <crtdbg.h>
#endif

using riffapp::Sequencer;

namespace
{
constexpr double kSr = 48000.0;

std::shared_ptr<const riff::Performance> share (riff::Performance p)
{
    return std::make_shared<const riff::Performance> (std::move (p));
}

struct Stereo { std::vector<float> left, right; };

Stereo render (Sequencer& s, double seconds, int block = 480)
{
    const auto n = (std::size_t) std::lround (seconds * kSr);
    Stereo out { std::vector<float> (n, 9.0f), std::vector<float> (n, 9.0f) };
    for (std::size_t i = 0; i < n; i += (std::size_t) block)
        s.process (out.left.data() + i, out.right.data() + i, (int) std::min<std::size_t> ((std::size_t) block, n - i));
    return out;
}

bool silent (std::span<const float> x)
{
    return std::all_of (x.begin(), x.end(), [] (float v) { return v == 0.0f; });
}

void setUp (Sequencer& s)
{
    s.prepare (kSr, 480);
    s.setPerformance (share (perftest::band()));
    s.setLoop (true);
}
} // namespace

TEST_CASE ("sequencer is silent until play", "[app][sequencer]")
{
    Sequencer s;
    setUp (s);
    const auto x = render (s, 0.5);
    REQUIRE (silent (x.left));
    REQUIRE (silent (x.right));
    REQUIRE_FALSE (s.isPlaying());
}

TEST_CASE ("play gives the same finite sound on both sides", "[app][sequencer]")
{
    Sequencer s;
    setUp (s);
    s.setMetronome (true);
    s.play();
    REQUIRE (s.isPlaying());
    const auto x = render (s, 1.0);
    REQUIRE (audiotest::rms (x.left) > 0.001);
    REQUIRE (audiotest::allFinite (x.left));
    REQUIRE (x.left == x.right);
    REQUIRE (s.positionTicks() == Catch::Approx (double (riff::kHalf)));        // one second at 120 BPM
}

TEST_CASE ("full levels stay within -1..1", "[app][sequencer]")
{
    Sequencer s;
    setUp (s);
    s.setMetronome (true);
    s.setLevels (1.0f, 1.0f, 1.0f, 1.0f);
    s.setGuitarSound ({ 1.0f, 1.0f, 1.0f });
    s.play();
    const auto x = render (s, 4.0);
    REQUIRE (std::all_of (x.left.begin(), x.left.end(), [] (float v) { return std::abs (v) <= 1.0f; }));
}

TEST_CASE ("metronome is heard only when switched on", "[app][sequencer]")
{
    auto p = perftest::oneBar();
    p.notes.clear();
    for (const bool on : { false, true })
    {
        Sequencer s;
        s.prepare (kSr, 480);
        s.setPerformance (share (p));
        s.setMetronome (on);
        s.play();
        REQUIRE (silent (render (s, 0.5).left) == ! on);
    }
}

TEST_CASE ("stop rewinds and fades out within 300 ms", "[app][sequencer]")
{
    Sequencer s;
    setUp (s);
    s.play();
    render (s, 0.2);                        // crash still rings
    s.stop();
    REQUIRE_FALSE (s.isPlaying());
    REQUIRE (s.positionTicks() == 0.0);
    const auto x = render (s, 0.5);
    REQUIRE (s.positionTicks() == 0.0);
    REQUIRE (silent (std::span<const float> (x.left).subspan ((std::size_t) (0.3 * kSr))));
}

TEST_CASE ("two runs from stop and play are identical", "[app][sequencer]")
{
    Sequencer s;
    setUp (s);
    s.play();
    const auto a = render (s, 2.5);
    s.stop();
    s.play();                               // at once, without a block in between
    const auto b = render (s, 2.5);
    REQUIRE (a.left == b.left);
    s.stop();
    render (s, 0.013);                      // still fading
    s.play();
    REQUIRE (a.left == render (s, 2.5).left);
}

TEST_CASE ("output does not depend on the block size", "[app][sequencer]")
{
    auto take = [] (int block)
    {
        Sequencer s;
        setUp (s);
        s.play();
        return render (s, 2.5, block).left;
    };
    const auto ref = take (480);
    for (const int block : { 1, 4096 })
    {
        const auto x = take (block);
        double worst = 0.0;
        for (std::size_t i = 0; i < x.size(); ++i)
            worst = std::max (worst, (double) std::abs (x[i] - ref[i]));
        REQUIRE (worst <= 1.0e-5);
    }
}

TEST_CASE ("without loop playback ends by itself and can start again", "[app][sequencer]")
{
    Sequencer s;
    setUp (s);
    s.setLoop (false);
    s.play();
    render (s, 2.1);                        // the bar lasts 2 s
    REQUIRE_FALSE (s.isPlaying());
    REQUIRE (s.positionTicks() == 0.0);
    REQUIRE (silent (std::span<const float> (render (s, 3.0).left).last (1000)));
    s.play();
    REQUIRE (s.isPlaying());
    REQUIRE (audiotest::rms (render (s, 0.5).left) > 0.001);
}

TEST_CASE ("swapping performances from another thread is safe", "[app][sequencer]")
{
    Sequencer s;
    setUp (s);
    s.play();
    std::thread writer ([&s]
    {
        for (int i = 0; i < 1000; ++i)
        {
            s.setPerformance (i % 7 == 0 ? nullptr
                                         : share (i % 2 == 0 ? perftest::band() : perftest::oneBar ({ 3, 4 })));
            s.collectGarbage();
            std::this_thread::yield();
        }
        s.setPerformance (share (perftest::band()));
    });
    const auto x = render (s, 2.0);
    writer.join();
    REQUIRE (audiotest::allFinite (x.left));
    REQUIRE (audiotest::rms (render (s, 1.0).left) > 0.001);
}

TEST_CASE ("retired performances are released on the message thread only", "[app][sequencer]")
{
    Sequencer s;
    s.prepare (kSr, 480);
    auto first = share (perftest::band());
    const std::weak_ptr<const riff::Performance> watch = first;
    s.setPerformance (std::move (first));
    s.play();
    render (s, 0.1);
    s.setPerformance (share (perftest::oneBar()));
    s.collectGarbage();                     // must not drop the new, not yet collected list
    render (s, 0.1);
    REQUIRE_FALSE (watch.expired());
    s.collectGarbage();
    REQUIRE (watch.expired());
    REQUIRE (audiotest::rms (render (s, 1.0).left) > 0.001);
}

TEST_CASE ("empty blocks and an unprepared sequencer are allowed", "[app][sequencer]")
{
    Sequencer raw;
    raw.play();
    float l[16], r[16];
    std::fill (std::begin (l), std::end (l), 9.0f);
    raw.process (l, r, 16);
    REQUIRE (silent (l));

    Sequencer s;
    setUp (s);
    s.play();
    s.process (nullptr, nullptr, 0);
    s.process (l, r, 0);
    REQUIRE (audiotest::rms (render (s, 0.5).left) > 0.001);
}

TEST_CASE ("master level 0 is silence", "[app][sequencer]")
{
    Sequencer s;
    setUp (s);
    s.setLevels (1.0f, 1.0f, 1.0f, 0.0f);
    s.play();
    REQUIRE (silent (render (s, 1.0).left));
}

#if defined(_MSC_VER) && defined(_DEBUG)
namespace
{
thread_local bool countHeapUse = false;
thread_local int heapUses = 0;

int heapHook (int, void*, size_t, int, long, const unsigned char*, int)
{
    if (countHeapUse)
        ++heapUses;
    return 1;
}
} // namespace

TEST_CASE ("process never touches the heap", "[app][sequencer]")
{
    Sequencer s;
    s.prepare (kSr, 480);
    s.setMetronome (true);
    s.setLoop (true);
    std::vector<float> l (480), r (480);

    heapUses = 0;
    const auto previous = _CrtSetAllocHook (heapHook);
    countHeapUse = true;
    { const std::vector<int> probe (10); }
    const int probeUses = heapUses;
    heapUses = 0;
    for (int i = 0; i < 600; ++i)
    {
        countHeapUse = false;
        if (i % 100 == 0)
            s.setPerformance (share (i % 200 == 0 ? perftest::band() : perftest::oneBar ({ 7, 8 })));
        if (i % 150 == 10)
            s.play();
        if (i % 150 == 120)
            s.stop();
        s.setTempo (100.0 + i);
        s.setGuitarSound ({ float (i % 10) / 10.0f, 0.5f, 0.8f });
        s.setLoop (i < 450);
        countHeapUse = true;
        s.process (l.data(), r.data(), 480);
    }
    countHeapUse = false;
    _CrtSetAllocHook (previous);
    REQUIRE (probeUses > 0);
    REQUIRE (heapUses == 0);
}
#endif

TEST_CASE ("tone mode: auto follows the texture, fixed modes win", "[app][sequencer]")
{
    Sequencer s;
    s.prepare (kSr, 480);
    auto ring = perftest::band();
    for (auto& n : ring.notes)
        n.artic = riff::LetRing;
    s.setPerformance (share (perftest::band()));
    CHECK_FALSE (s.cleanTone());
    s.setPerformance (share (ring));
    CHECK (s.cleanTone());
    s.setToneMode (riffapp::ToneMode::Distorted);
    CHECK_FALSE (s.cleanTone());
    s.setToneMode (riffapp::ToneMode::Clean);
    s.setPerformance (share (perftest::band()));
    CHECK (s.cleanTone());

    // The clean voice with room plays finite and bounded.
    s.setSpace (1.0f);
    s.setLevels (1.0f, 0.0f, 0.0f, 1.0f);
    s.play();
    const auto out = render (s, 2.0);
    CHECK (audiotest::allFinite (out.left));
    CHECK (std::all_of (out.left.begin(), out.left.end(), [] (float v) { return v >= -1.0f && v <= 1.0f; }));
    CHECK (audiotest::rms (out.left) > 0.01);
}
