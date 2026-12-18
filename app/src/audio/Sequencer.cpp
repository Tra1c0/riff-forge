#include "audio/Sequencer.h"

#include "audio/SoftLimit.h"

#include <algorithm>
#include <utility>

namespace riffapp
{
namespace
{
constexpr int kChunk = 256;                 // internal block; bounds the events per advance()
constexpr std::size_t kEventCapacity = 1024;
constexpr double kFadeSeconds = 0.05;       // after stop() (PRAXIS)
constexpr double kRingSeconds = 1.5;        // tail after the end without loop (PRAXIS)
constexpr double kGainRampSeconds = 0.02;   // level changes without zipper noise (PRAXIS)
constexpr std::uint32_t kPlayBit = 1;
}

// ---------------------------------------------------------------------------
// Message thread

void Sequencer::prepare (double sampleRate, int maxBlock)
{
    sampleRate_ = sampleRate > 0.0 ? sampleRate : 48000.0;
    chunkSize_ = std::clamp (maxBlock, 1, kChunk);
    guitar_.prepare (sampleRate_, GuitarSynth::kMaxStrings);
    room_.prepare (sampleRate_);
    drums_.prepare (sampleRate_);
    events_.reserve (kEventCapacity);
    for (auto* b : { &guitarBuffer_, &drumBuffer_, &clickBuffer_, &mix_ })
        b->assign ((std::size_t) kChunk, 0.0f);
    for (auto* g : { &guitarGain_, &drumGain_, &clickGain_, &masterGain_ })
        g->reset (sampleRate_, kGainRampSeconds);
    fadeStep_ = float (1.0 / (kFadeSeconds * sampleRate_));
    if (state_ != State::Running)
        state_ = State::Idle;
    takeSettings (true);
}

void Sequencer::setPerformance (std::shared_ptr<const riff::Performance> p)
{
    autoClean_ = p != nullptr && riff::prefersCleanTone (*p);
    {
        const juce::SpinLock::ScopedLockType guard (lock_);
        std::swap (pending_, p);
        pendingIsNew_ = true;
    }
    // p now holds the replaced list and is released here, outside the lock.
}

void Sequencer::collectGarbage()
{
    std::shared_ptr<const riff::Performance> retired;
    const juce::SpinLock::ScopedLockType guard (lock_);
    if (! pendingIsNew_)
        std::swap (pending_, retired);
    // guard is destroyed before retired, so the release happens outside the lock.
}

void Sequencer::setTempo (double bpm) { bpm_ = bpm; }
void Sequencer::setLoop (bool loop) { loop_ = loop; }
void Sequencer::setMetronome (bool on) { metronome_ = on; }

void Sequencer::setLevels (float guitar, float drums, float click, float master)
{
    guitarLevel_ = std::clamp (guitar, 0.0f, 1.0f);
    drumLevel_ = std::clamp (drums, 0.0f, 1.0f);
    clickLevel_ = std::clamp (click, 0.0f, 1.0f);
    masterLevel_ = std::clamp (master, 0.0f, 1.0f);
}

void Sequencer::setGuitarSound (const GuitarSound& s)
{
    drive_ = s.drive;
    tone_ = s.tone;
    guitarSoundLevel_ = s.level;
}

void Sequencer::setToneMode (ToneMode m) { toneMode_ = (int) m; }
void Sequencer::setSpace (float amount) { space_ = std::clamp (amount, 0.0f, 1.0f); }

bool Sequencer::cleanTone() const
{
    const auto mode = (ToneMode) toneMode_.load();
    return mode == ToneMode::Clean || (mode == ToneMode::Auto && autoClean_.load());
}

void Sequencer::play()
{
    // Only the message thread counts up; the audio thread at most clears the play
    // bit, which the exchange notices.
    auto c = command_.load();
    while ((c & kPlayBit) == 0 && ! command_.compare_exchange_weak (c, (c + 2) | kPlayBit)) {}
}

void Sequencer::stop()
{
    auto c = command_.load();
    while (! command_.compare_exchange_weak (c, (c + 2) & ~kPlayBit)) {}
    position_ = 0.0;
}

bool Sequencer::isPlaying() const { return (command_.load() & kPlayBit) != 0; }
double Sequencer::positionTicks() const { return isPlaying() ? position_.load() : 0.0; }

// ---------------------------------------------------------------------------
// Audio thread

void Sequencer::takePerformance()
{
    const juce::SpinLock::ScopedTryLockType guard (lock_);
    if (! guard.isLocked() || ! pendingIsNew_)
        return;
    std::swap (current_, pending_);         // pointers only, nothing is released here
    pendingIsNew_ = false;
    scheduler_.setPerformance (current_.get());
    guitar_.allOff();
}

void Sequencer::takeCommand()
{
    const auto c = command_.load();
    if (c == seenCommand_)
        return;
    seenCommand_ = c;
    if ((c & kPlayBit) != 0)
    {
        start();
        return;
    }
    scheduler_.rewind();
    guitar_.allOff();
    if (state_ != State::Idle)
        state_ = State::Fading;
}

void Sequencer::takeSettings (bool snap)
{
    scheduler_.setTiming (bpm_.load(), sampleRate_);
    scheduler_.setLoop (loop_.load());

    const GuitarSound s { drive_.load(), tone_.load(), guitarSoundLevel_.load(), cleanTone() };
    if (s.drive != sound_.drive || s.tone != sound_.tone || s.level != sound_.level || s.clean != sound_.clean)
    {
        sound_ = s;
        guitar_.setSound (s);
    }
    room_.set (space_.load(), s.clean, bpm_.load());

    const auto set = [snap] (Smoothed& gain, float target)
    {
        if (snap)
            gain.setCurrentAndTargetValue (target);
        else
            gain.setTargetValue (target);
    };
    set (guitarGain_, guitarLevel_.load());
    set (drumGain_, drumLevel_.load());
    set (clickGain_, metronome_.load() ? clickLevel_.load() : 0.0f);
    set (masterGain_, masterLevel_.load());
}

void Sequencer::silenceSynths()
{
    guitar_.reset();
    room_.reset();
    drums_.prepare (sampleRate_);           // only coefficients and state, no allocation
}

void Sequencer::start()
{
    // A full reset makes every run from the start sample-identical.
    silenceSynths();
    scheduler_.rewind();
    takeSettings (true);
    fade_ = 1.0f;
    state_ = State::Running;
}

void Sequencer::finish()
{
    auto expected = seenCommand_;
    const auto ended = seenCommand_ & ~kPlayBit;
    if (command_.compare_exchange_strong (expected, ended))
        seenCommand_ = ended;
    // Otherwise a newer command is waiting and is handled at the next block.
    state_ = State::Ringing;
    ringSamples_ = int (kRingSeconds * sampleRate_);
}

void Sequencer::handle (const ScheduledEvent& e)
{
    switch (e.kind)
    {
        case ScheduledEvent::Kind::NoteOff: guitar_.noteOff (e.string); break;
        case ScheduledEvent::Kind::NoteOn:
            guitar_.noteOn (e.string, e.midi, e.velocity, (e.artic & riff::PalmMute) != 0, (e.artic & riff::Dead) != 0,
                            (e.artic & riff::Harmonic) != 0);
            break;
        case ScheduledEvent::Kind::Drum: drums_.trigger (e.voice, e.velocity); break;
        case ScheduledEvent::Kind::Click: drums_.triggerClick (e.accent); break;
    }
}

void Sequencer::renderSynths (int from, int to)
{
    guitar_.render (guitarBuffer_.data() + from, to - from);
    room_.process (guitarBuffer_.data() + from, to - from);
    drums_.renderDrums (drumBuffer_.data() + from, to - from);
    drums_.renderClick (clickBuffer_.data() + from, to - from);
}

void Sequencer::renderChunk (float* mono, int numSamples)
{
    if (state_ == State::Idle)
    {
        std::fill (mono, mono + numSamples, 0.0f);
        return;
    }

    events_.clear();
    if (state_ == State::Running)
        scheduler_.advance (numSamples, events_);

    int done = 0;
    for (const auto& e : events_)
    {
        if (e.sampleOffset > done)
            renderSynths (done, e.sampleOffset);
        done = e.sampleOffset;
        handle (e);
    }
    if (done < numSamples)
        renderSynths (done, numSamples);

    for (int i = 0; i < numSamples; ++i)
    {
        const auto k = (std::size_t) i;
        if (state_ == State::Fading)
            fade_ = std::max (0.0f, fade_ - fadeStep_);
        const float sum = guitarBuffer_[k] * guitarGain_.getNextValue()
                          + drumBuffer_[k] * drumGain_.getNextValue()
                          + clickBuffer_[k] * clickGain_.getNextValue();
        mono[i] = softLimit (sum * masterGain_.getNextValue() * fade_);
    }

    if (state_ == State::Running)
    {
        position_ = scheduler_.positionTicks();
        if (scheduler_.finished())
            finish();
    }
    else if (state_ == State::Ringing)
    {
        ringSamples_ -= numSamples;
        if (ringSamples_ <= 0)
            state_ = State::Fading;
    }
    else if (fade_ <= 0.0f)
    {
        silenceSynths();
        state_ = State::Idle;
    }
}

void Sequencer::process (float* left, float* right, int numSamples)
{
    if (numSamples <= 0)
        return;
    if (sampleRate_ <= 0.0)
    {
        for (auto* channel : { left, right })
            if (channel != nullptr)
                std::fill (channel, channel + numSamples, 0.0f);
        return;
    }

    const juce::ScopedNoDenormals noDenormals;
    takePerformance();
    takeCommand();
    takeSettings (false);

    for (int done = 0; done < numSamples;)
    {
        const int n = std::min (chunkSize_, numSamples - done);
        renderChunk (mix_.data(), n);
        for (auto* channel : { left, right })
            if (channel != nullptr)
                std::copy (mix_.begin(), mix_.begin() + n, channel + done);
        done += n;
    }
}
} // namespace riffapp
