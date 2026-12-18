#pragma once

#include "audio/Biquad.h"
#include <riffcore/Model.h>
#include <riffcore/Rng.h>

namespace riffapp
{
// Synthesised drum guide (kick, snare, closed hi-hat, crash) and metronome click.
// No samples, no JUCE, no allocation. All sound parameters are PRAXIS.
// Each voice exists once; a new hit restarts it.
class DrumSynth
{
public:
    void prepare (double sampleRate);
    void trigger (riff::DrumVoice, int velocity);
    void triggerClick (bool accent);
    void renderDrums (float* mono, int numSamples);     // overwrites
    void renderClick (float* mono, int numSamples);     // overwrites

private:
    // Exponential envelope that falls by 60 dB over its decay time.
    struct Env
    {
        float value = 0.0f, factor = 0.0f;
        void start (float level, double decaySeconds, double sampleRate);
        float next();
        bool active() const { return value > 1.0e-5f; }
    };

    float noise();

    double sampleRate_ = 44100.0;
    riff::Rng rng_ { 1, std::uint64_t (riff::Stage::Synth) };

    // Kick: falling sine plus a short noise click.
    Env kickEnv_, kickClickEnv_;
    double kickPhase_ = 0.0, kickTime_ = 0.0;

    // Snare: band-passed noise plus a sine.
    Env snareNoiseEnv_, snareToneEnv_;
    Biquad snareBand_;
    double snarePhase_ = 0.0;

    Env hatEnv_, crashEnv_;
    Biquad hatHigh_, crashHigh_;

    Env clickEnv_;
    double clickPhase_ = 0.0, clickHz_ = 1000.0;
};
} // namespace riffapp
