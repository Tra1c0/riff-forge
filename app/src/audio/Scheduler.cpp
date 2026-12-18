#include "audio/Scheduler.h"

#include <algorithm>
#include <cmath>

namespace riffapp
{
namespace
{
constexpr std::int64_t kNone = -1;
constexpr double kMinBpm = 1.0, kMaxBpm = 1000.0;
}

void Scheduler::startCycle()
{
    nextNote_ = nextDrum_ = nextBar_ = 0;
    nextBeat_ = 0;
    offTick_.fill (kNone);
}

void Scheduler::rewind()
{
    now_ = anchorSample_ = 0;
    anchorTick_ = 0.0;
    cycleStart_ = 0;
    finished_ = false;
    startCycle();
}

void Scheduler::setPerformance (const riff::Performance* p)
{
    const double position = positionTicks();
    performance_ = p;
    length_ = p != nullptr ? std::max<std::int64_t> (0, p->totalLength()) : 0;
    rewind();
    if (length_ > 0)
        seek (std::fmod (position, double (length_)));
}

void Scheduler::seek (double tick)
{
    anchorTick_ = tick;
    // An event up to half a sample before the position still rounds to this sample.
    const double from = tick - 0.5 / samplesPerTick_;
    const auto& p = *performance_;
    while (nextNote_ < p.notes.size() && p.notes[nextNote_].on < from)
        ++nextNote_;
    while (nextDrum_ < p.drums.size() && p.drums[nextDrum_].on < from)
        ++nextDrum_;
    for (; nextBar_ < p.bars.size(); ++nextBar_, nextBeat_ = 0)
    {
        const auto& bar = p.bars[nextBar_];
        while (nextBeat_ < bar.sig.num && bar.start + nextBeat_ * bar.sig.beatTicks() < from)
            ++nextBeat_;
        if (nextBeat_ < bar.sig.num)
            break;
    }
}

void Scheduler::setTiming (double bpm, double sampleRate)
{
    bpm = std::isfinite (bpm) ? std::clamp (bpm, kMinBpm, kMaxBpm) : 120.0;
    sampleRate = std::isfinite (sampleRate) && sampleRate > 0.0 ? sampleRate : 48000.0;
    if (bpm == bpm_ && sampleRate == sampleRate_)
        return;
    anchorTick_ = absoluteTick();
    anchorSample_ = now_;
    bpm_ = bpm;
    sampleRate_ = sampleRate;
    samplesPerTick_ = sampleRate * 60.0 / (bpm * riff::kPpq);
}

void Scheduler::setLoop (bool loop)
{
    loop_ = loop;
    if (loop)
        finished_ = false;
}

double Scheduler::absoluteTick() const
{
    return anchorTick_ + double (now_ - anchorSample_) / samplesPerTick_;
}

std::int64_t Scheduler::sampleAt (std::int64_t cycleTick) const
{
    const double ticks = double (cycleStart_ + cycleTick) - anchorTick_;
    // After a tempo change an event that was due at now_ can round to just before it.
    return std::max<std::int64_t> (now_, anchorSample_ + std::llround (ticks * samplesPerTick_));
}

double Scheduler::positionTicks() const
{
    if (length_ <= 0)
        return 0.0;
    if (finished_)
        return double (length_);
    const double inCycle = absoluteTick() - double (cycleStart_);
    return std::clamp (inCycle >= double (length_) ? inCycle - double (length_) : inCycle, 0.0, double (length_));
}

bool Scheduler::finished() const { return finished_; }

void Scheduler::advance (int numSamples, std::vector<ScheduledEvent>& out)
{
    if (numSamples <= 0 || length_ <= 0 || finished_)
        return;

    const auto& p = *performance_;
    const std::int64_t start = now_, end = now_ + numSamples;

    for (;;)
    {
        // Earliest candidate wins; on a tie the order is note off, note on, drum,
        // click, end of the pass. Strict "<" keeps the first one tested.
        enum class Next { Off, On, Drum, Click, CycleEnd };
        Next next = Next::CycleEnd;
        std::int64_t best = end;
        const auto consider = [&] (std::int64_t sample, Next kind)
        {
            if (sample < best)
            {
                best = sample;
                next = kind;
            }
        };

        int offString = 0;
        for (int s = 0; s < kMaxStrings; ++s)
            if (offTick_[(std::size_t) s] != kNone)
            {
                const auto before = best;
                consider (sampleAt (offTick_[(std::size_t) s]), Next::Off);
                if (best < before)
                    offString = s;
            }
        if (nextNote_ < p.notes.size() && p.notes[nextNote_].on < length_)
            consider (sampleAt (p.notes[nextNote_].on), Next::On);
        if (nextDrum_ < p.drums.size() && p.drums[nextDrum_].on < length_)
            consider (sampleAt (p.drums[nextDrum_].on), Next::Drum);
        if (nextBar_ < p.bars.size())
        {
            const auto& bar = p.bars[nextBar_];
            const auto tick = bar.start + std::int64_t (nextBeat_) * bar.sig.beatTicks();
            if (tick < length_)
                consider (sampleAt (tick), Next::Click);
        }
        consider (sampleAt (length_), Next::CycleEnd);

        if (best >= end)
            break;

        ScheduledEvent e;
        e.sampleOffset = int (best - start);
        switch (next)
        {
            case Next::Off:
                e.kind = ScheduledEvent::Kind::NoteOff;
                e.string = offString;
                offTick_[(std::size_t) offString] = kNone;
                out.push_back (e);
                break;

            case Next::On:
            {
                const auto& n = p.notes[nextNote_++];
                if (n.string < 0 || n.string >= kMaxStrings)
                    break;
                e.kind = ScheduledEvent::Kind::NoteOn;
                e.string = n.string;
                e.midi = n.midi;
                e.velocity = n.velocity;
                e.artic = n.artic;
                offTick_[(std::size_t) n.string] = std::min<std::int64_t> (n.off, length_);
                out.push_back (e);
                break;
            }

            case Next::Drum:
            {
                const auto& d = p.drums[nextDrum_++];
                e.kind = ScheduledEvent::Kind::Drum;
                e.voice = d.voice;
                e.velocity = d.velocity;
                out.push_back (e);
                break;
            }

            case Next::Click:
                e.kind = ScheduledEvent::Kind::Click;
                e.accent = nextBeat_ == 0;
                out.push_back (e);
                if (++nextBeat_ >= p.bars[nextBar_].sig.num)
                {
                    ++nextBar_;
                    nextBeat_ = 0;
                }
                break;

            case Next::CycleEnd:
                cycleStart_ += length_;
                startCycle();
                if (! loop_)
                {
                    now_ = best;
                    finished_ = true;
                    return;
                }
                break;
        }
    }
    now_ = end;
}
} // namespace riffapp
