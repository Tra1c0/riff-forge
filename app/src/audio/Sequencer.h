#pragma once

#include "audio/DrumSynth.h"
#include "audio/GuitarSynth.h"
#include "audio/Scheduler.h"
#include "audio/Space.h"

#include <juce_audio_basics/juce_audio_basics.h>

#include <atomic>
#include <cstdint>
#include <memory>
#include <vector>

namespace riffapp
{
// Plays a Performance: scheduler, guitar, drum guide and metronome in one mono
// mix on both channels. process() runs on the audio thread and neither
// allocates, frees nor waits; all other methods belong to the message thread.
class Sequencer
{
public:
    // Allocates. Must not run at the same time as process(). Keeps position and playback.
    void prepare (double sampleRate, int maxBlock);

    void setPerformance (std::shared_ptr<const riff::Performance>);    // nullptr = nothing to play; applies from the next block
    void collectGarbage();                                             // releases the replaced performance once the audio thread has let go
    void setTempo (double bpm);                                        // independent of Performance::bpm
    void setLoop (bool);
    void setMetronome (bool);
    void setLevels (float guitar, float drums, float click, float master);   // each 0..1
    void setGuitarSound (const GuitarSound&);                         // GuitarSound::clean is ignored here: the tone mode decides
    void setToneMode (ToneMode);                                       // Auto: the texture of the performance chooses
    void setSpace (float amount);                                      // delay and reverb, 0..1
    bool cleanTone() const;                                            // the voice the current mode and performance give

    void play();                                                       // no effect while playing
    void stop();                                                       // fades out and rewinds; stop() + play() restarts at once
    bool isPlaying() const;                                            // turns false by itself at the end without loop
    double positionTicks() const;                                      // 0 while stopped

    void process (float* left, float* right, int numSamples);          // audio thread; overwrites, pointers may be nullptr

private:
    enum class State { Idle, Running, Fading, Ringing };

    void takePerformance();
    void takeCommand();
    void takeSettings (bool snap);
    void start();
    void finish();
    void silenceSynths();
    void handle (const ScheduledEvent&);
    void renderChunk (float* mono, int numSamples);
    void renderSynths (int from, int to);

    // Hand-over. The audio thread only swaps pointers under a try-lock, so a
    // replaced list ends up in pending_ and is freed on the message thread.
    juce::SpinLock lock_;
    std::shared_ptr<const riff::Performance> pending_;
    bool pendingIsNew_ = false;
    std::shared_ptr<const riff::Performance> current_;                 // audio thread

    // Bit 0: playing. Upper bits: count of play and stop calls, so that a quick
    // stop() + play() between two blocks still restarts.
    std::atomic<std::uint32_t> command_ { 0 };
    std::atomic<double> position_ { 0.0 };
    std::atomic<double> bpm_ { 120.0 };
    std::atomic<bool> loop_ { false }, metronome_ { false };
    std::atomic<float> guitarLevel_ { 0.6f }, drumLevel_ { 0.6f }, clickLevel_ { 0.5f }, masterLevel_ { 0.8f };   // PRAXIS
    std::atomic<int> toneMode_ { (int) ToneMode::Auto };
    std::atomic<bool> autoClean_ { false };
    std::atomic<float> space_ { 0.35f };                               // PRAXIS
    std::atomic<float> drive_ { GuitarSound {}.drive }, tone_ { GuitarSound {}.tone }, guitarSoundLevel_ { GuitarSound {}.level };

    // Audio thread from here on.
    using Smoothed = juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear>;
    double sampleRate_ = 0.0;                                          // 0 = not prepared
    int chunkSize_ = 0;
    State state_ = State::Idle;
    std::uint32_t seenCommand_ = 0;
    int ringSamples_ = 0;
    float fade_ = 1.0f, fadeStep_ = 0.0f;
    GuitarSound sound_;
    Smoothed guitarGain_, drumGain_, clickGain_, masterGain_;
    Scheduler scheduler_;
    GuitarSynth guitar_;
    Space room_;
    DrumSynth drums_;
    std::vector<ScheduledEvent> events_;
    std::vector<float> guitarBuffer_, drumBuffer_, clickBuffer_, mix_;
};
} // namespace riffapp
