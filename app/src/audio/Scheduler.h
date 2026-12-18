#pragma once

#include <riffcore/Performance.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace riffapp
{
struct ScheduledEvent
{
    enum class Kind { NoteOff, NoteOn, Drum, Click };   // order within one sample
    Kind kind = Kind::NoteOn;
    int sampleOffset = 0;
    int string = 0;
    int midi = 0;
    int velocity = 0;
    std::uint16_t artic = 0;
    riff::DrumVoice voice = riff::DrumVoice::Kick;
    bool accent = false;
};

// Turns the tick positions of a Performance into sample offsets. Timing only, no
// audio, no JUCE. Nothing here allocates except a growing output vector.
//
// Event at absolute tick T (cycle * length + position):
//     sample = anchorSample + llround ((T - anchorTick) * samplesPerTick)
// so rounding errors never add up over loops.
class Scheduler
{
public:
    void setPerformance (const riff::Performance*);          // may be nullptr; keeps the tick position modulo the new length
    void setTiming (double bpm, double sampleRate);          // re-anchors at the current position; no-op if nothing changed
    void setLoop (bool);
    void rewind();
    void advance (int numSamples, std::vector<ScheduledEvent>& out);   // appends; out keeps its capacity
    double positionTicks() const;                            // within the list; its length once finished
    bool finished() const;                                   // only when loop is off

    static constexpr int kMaxStrings = 8;

private:
    void seek (double tick);
    void startCycle();
    std::int64_t sampleAt (std::int64_t cycleTick) const;
    double absoluteTick() const;

    const riff::Performance* performance_ = nullptr;
    std::int64_t length_ = 0;
    double bpm_ = 120.0, sampleRate_ = 48000.0;
    double samplesPerTick_ = 48000.0 * 60.0 / (120.0 * riff::kPpq);   // matches bpm_ and sampleRate_
    bool loop_ = false, finished_ = false;

    std::int64_t now_ = 0;                                   // next sample to schedule
    std::int64_t anchorSample_ = 0;
    double anchorTick_ = 0.0;
    std::int64_t cycleStart_ = 0;                            // absolute tick of the running loop pass

    std::size_t nextNote_ = 0, nextDrum_ = 0, nextBar_ = 0;
    int nextBeat_ = 0;
    std::array<std::int64_t, kMaxStrings> offTick_ {};       // pending note off per string, kNone if silent
};
} // namespace riffapp
