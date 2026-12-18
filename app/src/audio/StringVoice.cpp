#include "audio/StringVoice.h"

#include <riffcore/Rng.h>

#include <algorithm>
#include <cmath>

namespace riffapp
{
namespace
{
constexpr double kPi = 3.14159265358979323846;

// Sound parameters, all PRAXIS (phase 6 plan, P6.1).
constexpr double kT60Open = 4.0, kT60PalmMute = 0.18, kT60Dead = 0.04, kT60Release = 0.05;
constexpr float kBrightOpen = 0.3f, kBrightMuted = 0.5f;
constexpr double kT60Harmonic = 3.0;
constexpr float kBrightHarmonic = 0.08f;
constexpr float kHarmonicNoise = 0.05f;          // a trace of pick noise on top of the sine
constexpr double kPickPosition = 0.13;           // pick-position comb, fraction of the loop
constexpr double kDcCutoffHz = 20.0;              // output DC blocker
constexpr float kSilence = 1.0e-5f;
constexpr int kSilentSamplesToStop = 4096;

// The tuning allpass covers fractional delays in [kMinFrac, 1 + kMinFrac) so it
// never has to produce a near-zero delay (Jaffe & Smith 1983, as described in
// J. O. Smith, Physical Audio Signal Processing, "Extended Karplus-Strong").
constexpr double kMinFrac = 0.1;
} // namespace

void StringVoice::prepare (double sampleRate, double lowestHz)
{
    sampleRate_ = sampleRate > 0.0 ? sampleRate : 44100.0;
    lowestHz_ = std::max (lowestHz, 1.0);
    const auto size = (std::size_t) std::ceil (sampleRate_ / lowestHz_) + 2;
    line_.assign (size, 0.0f);
    scratch_.assign (size, 0.0f);
    dcR_ = (float) std::exp (-2.0 * kPi * kDcCutoffHz / sampleRate_);
    reset();
}

void StringVoice::reset()
{
    std::fill (line_.begin(), line_.end(), 0.0f);
    length_ = 0;
    pos_ = 0;
    dampPrev_ = apX1_ = apY1_ = dcX1_ = dcY1_ = 0.0f;
    active_ = false;
    quietSamples_ = 0;
}

void StringVoice::setDecay (double t60Seconds)
{
    // Loss per loop pass from the decay time: rho = 10^(-3 / (hz * T60)).
    rho_ = (float) std::pow (10.0, -3.0 / (hz_ * t60Seconds));
}

void StringVoice::noteOn (double hz, float velocity01, bool palmMute, bool dead, std::uint64_t noiseSeed, bool harmonic)
{
    if (line_.empty())
        return;

    hz_ = std::clamp (hz, lowestHz_, sampleRate_ / 8.0);
    const float velocity = std::clamp (velocity01, 0.0f, 1.0f);
    harmonic = harmonic && ! dead;
    brightness_ = harmonic ? kBrightHarmonic : ((palmMute || dead) ? kBrightMuted : kBrightOpen);
    setDecay (dead ? kT60Dead : (palmMute ? (harmonic ? kT60PalmMute * 2.0 : kT60PalmMute) : (harmonic ? kT60Harmonic : kT60Open)));

    // Loop length sr / hz = integer delay + damping filter delay + allpass delay.
    // The damping filter y = (1 - S) x[n] + S x[n-1] has its phase delay taken at
    // the fundamental, the allpass gets the rest (first-order allpass
    // interpolation, eta = (1 - d) / (1 + d)).
    const double w = 2.0 * kPi * hz_ / sampleRate_;
    const double s = brightness_;
    const double dampDelay = std::atan2 (s * std::sin (w), (1.0 - s) + s * std::cos (w)) / w;
    const double rest = sampleRate_ / hz_ - dampDelay;
    int length = (int) std::floor (rest - kMinFrac);
    length = std::clamp (length, 2, (int) line_.size());
    const double frac = rest - length;
    eta_ = (float) ((1.0 - frac) / (1.0 + frac));
    length_ = length;

    // Excitation: noise -1..1, one-pole lowpass (twice for palm mute), pick-position comb.
    riff::Rng rng (noiseSeed, std::uint64_t (riff::Stage::Synth));
    for (int i = 0; i < length; ++i)
        scratch_[(std::size_t) i] = float (double (rng.next()) / 4294967295.0 * 2.0 - 1.0);

    const float c = 0.2f + 0.7f * velocity; // smoothing coefficient: louder = brighter
    const int passes = palmMute ? 2 : 1;
    for (int p = 0; p < passes; ++p)
    {
        float y = 0.0f;
        for (int i = 0; i < length; ++i)
        {
            y = c * scratch_[(std::size_t) i] + (1.0f - c) * y;
            scratch_[(std::size_t) i] = y;
        }
    }

    const int offset = std::max (1, (int) std::lround (kPickPosition * length));
    float peak = 0.0f;
    for (int i = 0; i < length; ++i)
    {
        float v = scratch_[(std::size_t) i] - scratch_[(std::size_t) ((i - offset + length) % length)];
        if (harmonic)
            v = (float) std::sin (2.0 * kPi * i / length) + kHarmonicNoise * v;
        line_[(std::size_t) i] = v;
        peak = std::max (peak, std::abs (v));
    }

    // Normalise the excitation to a peak of 1, then scale with the velocity, so
    // loudness does not depend on the noise draw.
    const float gain = peak > 0.0f ? velocity / peak : 0.0f;
    for (int i = 0; i < length; ++i)
        line_[(std::size_t) i] *= gain;

    pos_ = 0;
    dampPrev_ = apX1_ = apY1_ = 0.0f;
    quietSamples_ = 0;
    active_ = true;
}

void StringVoice::noteOff()
{
    if (active_)
        rho_ = std::min (rho_, (float) std::pow (10.0, -3.0 / (hz_ * kT60Release)));
}

float StringVoice::tick()
{
    if (! active_)
        return 0.0f;

    const float x = line_[(std::size_t) pos_];

    const float damped = (1.0f - brightness_) * x + brightness_ * dampPrev_;
    dampPrev_ = x;

    const float tuned = eta_ * damped + apX1_ - eta_ * apY1_;
    apX1_ = damped;
    apY1_ = tuned;

    line_[(std::size_t) pos_] = rho_ * tuned;
    if (++pos_ >= length_)
        pos_ = 0;

    const float y = x - dcX1_ + dcR_ * dcY1_;
    dcX1_ = x;
    dcY1_ = y;

    if (std::abs (y) < kSilence)
    {
        if (++quietSamples_ >= kSilentSamplesToStop)
        {
            active_ = false;
            std::fill (line_.begin(), line_.end(), 0.0f);
            dampPrev_ = apX1_ = apY1_ = dcX1_ = dcY1_ = 0.0f;
            return 0.0f;
        }
    }
    else
    {
        quietSamples_ = 0;
    }
    return y;
}

bool StringVoice::active() const { return active_; }
} // namespace riffapp
