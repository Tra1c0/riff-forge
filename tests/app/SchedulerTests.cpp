#include "audio/Scheduler.h"
#include "support/PerformanceFixtures.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

using riffapp::ScheduledEvent;
using riffapp::Scheduler;
using Kind = ScheduledEvent::Kind;

namespace
{
struct Timed
{
    std::int64_t sample = 0;
    Kind kind = Kind::NoteOn;
    int midi = 0;
    bool accent = false;
    bool operator== (const Timed&) const = default;
};

// Advances by total samples in blocks and returns events at absolute samples.
std::vector<Timed> run (Scheduler& s, std::int64_t total, int block)
{
    std::vector<Timed> out;
    std::vector<ScheduledEvent> events;
    for (std::int64_t done = 0; done < total;)
    {
        const int n = (int) std::min<std::int64_t> (block, total - done);
        events.clear();
        s.advance (n, events);
        for (const auto& e : events)
        {
            REQUIRE (e.sampleOffset >= 0);
            REQUIRE (e.sampleOffset < n);
            out.push_back ({ done + e.sampleOffset, e.kind, e.midi, e.accent });
        }
        done += n;
    }
    return out;
}

std::vector<std::int64_t> samplesOf (const std::vector<Timed>& events, Kind kind)
{
    std::vector<std::int64_t> out;
    for (const auto& e : events)
        if (e.kind == kind)
            out.push_back (e.sample);
    return out;
}
} // namespace

TEST_CASE ("quarter notes fall on exact samples and the loop follows without a gap", "[app][scheduler]")
{
    const auto p = perftest::oneBar();
    Scheduler s;
    s.setPerformance (&p);
    s.setTiming (120.0, 48000.0);
    s.setLoop (true);
    const auto on = samplesOf (run (s, 100000, 512), Kind::NoteOn);
    REQUIRE (on == std::vector<std::int64_t> { 0, 24000, 48000, 72000, 96000 });
}

TEST_CASE ("no drift over 100 loops at an uneven tempo", "[app][scheduler]")
{
    const auto p = perftest::oneBar();
    Scheduler s;
    s.setPerformance (&p);
    s.setTiming (137.0, 44100.0);
    s.setLoop (true);
    const double spt = 44100.0 * 60.0 / (137.0 * riff::kPpq);
    const auto on = samplesOf (run (s, std::llround (100 * riff::kWhole * spt), 441), Kind::NoteOn);
    REQUIRE (on.size() == 400);
    double worst = 0.0;
    for (std::size_t i = 0; i < on.size(); ++i)
        worst = std::max (worst, std::abs (double (on[i]) - double (i) * riff::kQuarter * spt));
    REQUIRE (worst <= 0.5 + 1.0e-6);
}

TEST_CASE ("event positions do not depend on the block size", "[app][scheduler]")
{
    const auto p = perftest::band();
    auto events = [&p] (int block)
    {
        Scheduler s;
        s.setPerformance (&p);
        s.setTiming (173.0, 44100.0);
        s.setLoop (true);
        return run (s, 200000, block);
    };
    const auto ref = events (1);
    REQUIRE (ref.size() > 50);
    for (const int block : { 64, 441, 4096 })
        REQUIRE (events (block) == ref);
}

TEST_CASE ("events of one sample come as note off, note on, drum, click", "[app][scheduler]")
{
    const auto p = perftest::band();
    Scheduler s;
    s.setPerformance (&p);
    s.setTiming (120.0, 48000.0);
    s.setLoop (true);
    std::vector<Kind> atBeat, atLoop;
    for (const auto& e : run (s, 96001, 480))
    {
        if (e.sample == 24000)
            atBeat.push_back (e.kind);
        if (e.sample == 96000)
            atLoop.push_back (e.kind);
    }
    REQUIRE (atBeat == std::vector<Kind> { Kind::NoteOff, Kind::NoteOff, Kind::NoteOn, Kind::NoteOn, Kind::Drum, Kind::Click });
    REQUIRE (atLoop == std::vector<Kind> { Kind::NoteOff, Kind::NoteOff, Kind::NoteOn, Kind::NoteOn, Kind::Drum, Kind::Drum, Kind::Click });
}

TEST_CASE ("clicks fall on every beat with the first one accented", "[app][scheduler]")
{
    for (const riff::TimeSig sig : { riff::TimeSig { 4, 4 }, riff::TimeSig { 7, 8 } })
    {
        const auto p = perftest::oneBar (sig);
        Scheduler s;
        s.setPerformance (&p);
        s.setTiming (120.0, 48000.0);
        std::vector<bool> accents;
        for (const auto& e : run (s, 200000, 512))
            if (e.kind == Kind::Click)
                accents.push_back (e.accent);
        REQUIRE (accents.size() == (std::size_t) sig.num);
        REQUIRE (accents.front());
        REQUIRE (std::count (accents.begin(), accents.end(), true) == 1);
    }
}

TEST_CASE ("without loop the list ends once and stays finished", "[app][scheduler]")
{
    auto p = perftest::oneBar();
    p.notes.back().off += 3500;             // rings past the end
    Scheduler s;
    s.setPerformance (&p);
    s.setTiming (120.0, 48000.0);
    s.setLoop (false);
    REQUIRE_FALSE (s.finished());
    const auto events = run (s, 96001, 512);
    REQUIRE (s.finished());
    REQUIRE (samplesOf (events, Kind::NoteOn).size() == 4);
    REQUIRE (samplesOf (events, Kind::NoteOff).back() == 96000);
    REQUIRE (run (s, 200000, 512).empty());
    s.rewind();
    REQUIRE_FALSE (s.finished());
    REQUIRE (samplesOf (run (s, 96000, 512), Kind::NoteOn).size() == 4);
}

TEST_CASE ("tempo change inside a bar keeps the position and moves the next event", "[app][scheduler]")
{
    const auto p = perftest::oneBar();
    Scheduler s;
    s.setPerformance (&p);
    s.setTiming (120.0, 48000.0);
    s.setLoop (true);
    run (s, 36000, 512);                    // tick 10080
    REQUIRE (s.positionTicks() == Catch::Approx (10080.0));
    s.setTiming (60.0, 48000.0);
    REQUIRE (s.positionTicks() == Catch::Approx (10080.0));
    // 3360 ticks (an eighth) to the next beat at 50/7 samples per tick.
    REQUIRE (samplesOf (run (s, 30000, 512), Kind::NoteOn) == std::vector<std::int64_t> { 24000 });
}

TEST_CASE ("repeated tempo changes never lose or double an event", "[app][scheduler]")
{
    const auto p = perftest::oneBar();
    Scheduler s;
    s.setPerformance (&p);
    s.setLoop (true);
    std::vector<int> midi;
    std::vector<ScheduledEvent> events;
    for (int i = 0; i < 20000; ++i)
    {
        s.setTiming (i % 2 == 0 ? 400.0 : 30.0, 44100.0);
        events.clear();
        s.advance (37, events);
        for (const auto& e : events)
        {
            REQUIRE (e.sampleOffset >= 0);
            REQUIRE (e.sampleOffset < 37);
            if (e.kind == Kind::NoteOn)
                midi.push_back (e.midi);
        }
    }
    REQUIRE (midi.size() > 12);
    for (std::size_t i = 0; i < midi.size(); ++i)
        REQUIRE (midi[i] == 40 + int (i % 4));
}

TEST_CASE ("sample rate change inside a bar keeps the position", "[app][scheduler]")
{
    const auto p = perftest::oneBar();
    Scheduler s;
    s.setPerformance (&p);
    s.setTiming (120.0, 48000.0);
    s.setLoop (true);
    run (s, 36000, 512);
    s.setTiming (120.0, 44100.0);
    REQUIRE (s.positionTicks() == Catch::Approx (10080.0));
    REQUIRE (samplesOf (run (s, 12000, 512), Kind::NoteOn) == std::vector<std::int64_t> { 11025 });
}

TEST_CASE ("no list and an empty list give no events", "[app][scheduler]")
{
    Scheduler s;
    s.setTiming (120.0, 48000.0);
    s.setLoop (true);
    REQUIRE (run (s, 10000, 512).empty());
    const riff::Performance empty;
    s.setPerformance (&empty);
    REQUIRE (run (s, 10000, 512).empty());
    REQUIRE (s.positionTicks() == 0.0);
    const auto p = perftest::oneBar();
    s.setPerformance (&p);
    run (s, 10000, 512);
    s.setPerformance (nullptr);
    REQUIRE (run (s, 10000, 512).empty());
}

TEST_CASE ("a shorter list wraps the position into its length", "[app][scheduler]")
{
    const auto longer = perftest::oneBar();
    const auto shorter = perftest::oneBar ({ 3, 4 });
    Scheduler s;
    s.setPerformance (&longer);
    s.setTiming (120.0, 48000.0);
    s.setLoop (true);
    run (s, 84000, 512);                    // tick 23520
    s.setPerformance (&shorter);            // length 20160
    REQUIRE (s.positionTicks() == Catch::Approx (3360.0));
    REQUIRE (samplesOf (run (s, 13000, 512), Kind::NoteOn) == std::vector<std::int64_t> { 12000 });
}
