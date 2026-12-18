#include "audio/DrumSynth.h"

#include <algorithm>
#include <cmath>

namespace riffapp
{
namespace
{
constexpr double kPi = 3.14159265358979323846;
constexpr double kTwoPi = 2.0 * kPi;

// Sound parameters, all PRAXIS (phase 6 plan, P6.3). "Decay" is the time to -60 dB.
constexpr double kKickStartHz = 120.0, kKickEndHz = 45.0, kKickSweep = 0.060, kKickDecay = 0.180;
constexpr double kKickClickDecay = 0.002;
constexpr double kSnareBandHz = 1800.0, kSnareBandQ = 1.2, kSnareNoiseDecay = 0.140;
constexpr double kSnareToneHz = 190.0, kSnareToneDecay = 0.080;
constexpr double kHatHighHz = 7000.0, kHatDecay = 0.040;
constexpr double kCrashHighHz = 4000.0, kCrashDecay = 0.900;
constexpr double kClickHz = 1000.0, kClickAccentHz = 1500.0, kClickDecay = 0.020;
constexpr double kButterworthQ = 0.7071067811865476;

// Mix levels per voice (PRAXIS); the sum is hard-limited to -1..1.
constexpr float kKickLevel = 0.6f, kKickClickLevel = 0.25f;
constexpr float kSnareNoiseLevel = 0.7f, kSnareToneLevel = 0.3f;
constexpr float kHatLevel = 0.5f, kCrashLevel = 0.5f, kClickLevel = 0.5f;

float velocityGain (int velocity) { return std::clamp (velocity, 0, 127) / 127.0f; }
} // namespace

void DrumSynth::Env::start (float level, double decaySeconds, double sampleRate)
{
    value = level;
    factor = (float) std::pow (10.0, -3.0 / (decaySeconds * sampleRate));
}

float DrumSynth::Env::next()
{
    if (! active())
    {
        value = 0.0f;
        return 0.0f;
    }
    const float v = value;
    value *= factor;
    return v;
}

void DrumSynth::prepare (double sampleRate)
{
    sampleRate_ = sampleRate > 0.0 ? sampleRate : 44100.0;
    rng_ = riff::Rng (1, std::uint64_t (riff::Stage::Synth));

    kickEnv_ = kickClickEnv_ = snareNoiseEnv_ = snareToneEnv_ = hatEnv_ = crashEnv_ = clickEnv_ = Env {};
    kickPhase_ = kickTime_ = snarePhase_ = clickPhase_ = 0.0;

    snareBand_.set (Biquad::Type::BandPass, sampleRate_, kSnareBandHz, kSnareBandQ);
    hatHigh_.set (Biquad::Type::HighPass, sampleRate_, std::min (kHatHighHz, 0.45 * sampleRate_), kButterworthQ);
    crashHigh_.set (Biquad::Type::HighPass, sampleRate_, std::min (kCrashHighHz, 0.45 * sampleRate_), kButterworthQ);
    snareBand_.reset();
    hatHigh_.reset();
    crashHigh_.reset();
}

float DrumSynth::noise()
{
    return float (double (rng_.next()) / 4294967295.0 * 2.0 - 1.0);
}

void DrumSynth::trigger (riff::DrumVoice voice, int velocity)
{
    const float g = velocityGain (velocity);
    switch (voice)
    {
        case riff::DrumVoice::Kick:
            kickEnv_.start (g * kKickLevel, kKickDecay, sampleRate_);
            kickClickEnv_.start (g * kKickClickLevel, kKickClickDecay, sampleRate_);
            kickPhase_ = 0.0;
            kickTime_ = 0.0;
            break;
        case riff::DrumVoice::Snare:
            snareNoiseEnv_.start (g * kSnareNoiseLevel, kSnareNoiseDecay, sampleRate_);
            snareToneEnv_.start (g * kSnareToneLevel, kSnareToneDecay, sampleRate_);
            snarePhase_ = 0.0;
            snareBand_.reset();
            break;
        case riff::DrumVoice::HatClosed:
            hatEnv_.start (g * kHatLevel, kHatDecay, sampleRate_);
            hatHigh_.reset();
            break;
        case riff::DrumVoice::Crash:
            crashEnv_.start (g * kCrashLevel, kCrashDecay, sampleRate_);
            crashHigh_.reset();
            break;
    }
}

void DrumSynth::triggerClick (bool accent)
{
    clickHz_ = accent ? kClickAccentHz : kClickHz;
    clickEnv_.start (kClickLevel, kClickDecay, sampleRate_);
    clickPhase_ = 0.0;
}

void DrumSynth::renderDrums (float* mono, int numSamples)
{
    if (mono == nullptr)
        return;
    const double dt = 1.0 / sampleRate_;
    for (int i = 0; i < numSamples; ++i)
    {
        float out = 0.0f;

        if (kickEnv_.active() || kickClickEnv_.active())
        {
            // Exponential pitch fall from 120 to 45 Hz over 60 ms, then constant.
            const double hz = kickTime_ < kKickSweep
                                  ? kKickStartHz * std::pow (kKickEndHz / kKickStartHz, kickTime_ / kKickSweep)
                                  : kKickEndHz;
            out += kickEnv_.next() * (float) std::sin (kickPhase_);
            if (kickClickEnv_.active())
                out += kickClickEnv_.next() * noise();
            kickPhase_ = std::fmod (kickPhase_ + kTwoPi * hz * dt, kTwoPi);
            kickTime_ += dt;
        }

        if (snareNoiseEnv_.active() || snareToneEnv_.active())
        {
            out += snareNoiseEnv_.next() * snareBand_.process (noise());
            out += snareToneEnv_.next() * (float) std::sin (snarePhase_);
            snarePhase_ = std::fmod (snarePhase_ + kTwoPi * kSnareToneHz * dt, kTwoPi);
        }

        if (hatEnv_.active())
            out += hatEnv_.next() * hatHigh_.process (noise());

        if (crashEnv_.active())
            out += crashEnv_.next() * crashHigh_.process (noise());

        mono[i] = std::clamp (out, -1.0f, 1.0f);
    }
}

void DrumSynth::renderClick (float* mono, int numSamples)
{
    if (mono == nullptr)
        return;
    const double step = kTwoPi * clickHz_ / sampleRate_;
    for (int i = 0; i < numSamples; ++i)
    {
        if (! clickEnv_.active())
        {
            mono[i] = 0.0f;
            continue;
        }
        // Cosine so the click is non-zero on its first sample.
        mono[i] = clickEnv_.next() * (float) std::cos (clickPhase_);
        clickPhase_ = std::fmod (clickPhase_ + step, kTwoPi);
    }
}
} // namespace riffapp
