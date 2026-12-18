#pragma once

#include <cstdint>
#include <vector>

namespace riffapp
{
// Plucked string of the Karplus-Strong family (Karplus & Strong 1983) with the
// extensions of Jaffe & Smith 1983: first-order allpass for the fractional part
// of the loop delay, pick-position comb, decay set per loop pass.
// All sound parameters are PRAXIS. No JUCE, no allocation after prepare().
class StringVoice
{
public:
    void prepare (double sampleRate, double lowestHz);     // allocates the delay line once
    void reset();                                          // silent at once, no allocation
    // harmonic: a near-pure tone (one sine period as excitation, little damping) instead of a plucked noise burst.
    void noteOn (double hz, float velocity01, bool palmMute, bool dead, std::uint64_t noiseSeed, bool harmonic = false);
    void noteOff();
    float tick();
    bool active() const;

private:
    void setDecay (double t60Seconds);

    double sampleRate_ = 44100.0;
    double lowestHz_ = 30.0;
    double hz_ = 0.0;
    std::vector<float> line_;
    std::vector<float> scratch_; // excitation work buffer, same size as line_
    int length_ = 0;          // integer loop delay in samples
    int pos_ = 0;

    float brightness_ = 0.3f; // S of the damping filter
    float rho_ = 0.0f;        // loss per loop pass
    float eta_ = 0.0f;        // tuning allpass coefficient

    float dampPrev_ = 0.0f;   // x[n-1] of the damping filter
    float apX1_ = 0.0f, apY1_ = 0.0f;
    float dcX1_ = 0.0f, dcY1_ = 0.0f, dcR_ = 0.997f;

    bool active_ = false;
    int quietSamples_ = 0;
};
} // namespace riffapp
