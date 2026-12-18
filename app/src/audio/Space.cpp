#include "audio/Space.h"

#include <algorithm>
#include <cmath>

namespace riffapp
{
namespace
{
constexpr double kMaxDelaySeconds = 2.0;
constexpr double kDelayBeats = 0.75;                     // dotted eighth
constexpr double kRepeatLowPassHz = 3000.0;              // repeats get darker each time
constexpr float kCleanDelay = 0.30f, kCleanFeedback = 0.38f, kCleanReverb = 0.30f;
constexpr float kDriveDelay = 0.06f, kDriveFeedback = 0.25f, kDriveReverb = 0.08f;
constexpr float kRoomSize = 0.6f, kDamping = 0.45f;
constexpr int kBlock = 256;
} // namespace

void Space::prepare (double sampleRate)
{
    sampleRate_ = sampleRate > 0.0 ? sampleRate : 44100.0;
    delay_.assign ((std::size_t) std::ceil (kMaxDelaySeconds * sampleRate_) + 1, 0.0f);
    wet_.assign ((std::size_t) kBlock, 0.0f);
    // The reverb runs fully wet with fixed parameters; the mix happens here. Its parameters are never changed while
    // playing, so its internal smoothing never ramps and every run from reset() is sample-identical.
    juce::Reverb::Parameters p;
    p.roomSize = kRoomSize;
    p.damping = kDamping;
    p.wetLevel = 1.0f / 3.0f;                             // juce scales wet by 3 and splits it by width: gain 0.5
    p.dryLevel = 0.0f;
    p.width = 0.0f;
    reverb_.setParameters (p);
    reverb_.setSampleRate (sampleRate_);                  // resets the smoothing to the targets
    damp_ = (float) std::exp (-2.0 * juce::MathConstants<double>::pi * kRepeatLowPassHz / sampleRate_);
    amount_ = -1.0f;
    bpm_ = 0.0;
    set (0.0f, false, 120.0);
    reset();
}

void Space::reset()
{
    std::fill (delay_.begin(), delay_.end(), 0.0f);
    write_ = 0;
    dampState_ = 0.0f;
    reverb_.reset();
}

void Space::set (float amount, bool clean, double bpm)
{
    amount = std::clamp (amount, 0.0f, 1.0f);
    if (amount == amount_ && clean == clean_ && bpm == bpm_)
        return;
    amount_ = amount;
    clean_ = clean;
    bpm_ = bpm;

    const double seconds = kDelayBeats * 60.0 / std::clamp (bpm, 20.0, 400.0);
    delaySamples_ = std::clamp ((int) std::lround (seconds * sampleRate_), 1, (int) delay_.size() - 1);
    delayMix_ = amount * (clean ? kCleanDelay : kDriveDelay);
    feedback_ = clean ? kCleanFeedback : kDriveFeedback;
    reverbMix_ = 2.0f * amount * (clean ? kCleanReverb : kDriveReverb);    // undoes the reverb's own gain of 0.5
}

void Space::process (float* mono, int numSamples)
{
    if (mono == nullptr || numSamples <= 0 || delay_.empty())
        return;
    for (int done = 0; done < numSamples; done += kBlock)
        processBlock (mono + done, std::min (kBlock, numSamples - done));
}

void Space::processBlock (float* mono, int numSamples)
{
    const int size = (int) delay_.size();
    for (int i = 0; i < numSamples; ++i)
    {
        int read = write_ - delaySamples_;
        if (read < 0)
            read += size;
        const float repeat = delay_[(std::size_t) read];
        dampState_ = (1.0f - damp_) * repeat + damp_ * dampState_;
        delay_[(std::size_t) write_] = mono[i] + feedback_ * dampState_;
        if (++write_ >= size)
            write_ = 0;
        mono[i] += delayMix_ * repeat;
        wet_[(std::size_t) i] = mono[i];
    }
    reverb_.processMono (wet_.data(), numSamples);
    for (int i = 0; i < numSamples; ++i)
        mono[i] += reverbMix_ * wet_[(std::size_t) i];
}
} // namespace riffapp
