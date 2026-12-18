#pragma once

#include <juce_audio_basics/juce_audio_basics.h>

#include <vector>

namespace riffapp
{
// Room for the guitar: a tempo-synced delay (dotted eighth, damped repeats) and juce::Reverb (Freeverb), mono.
// amount 0..1 scales both; the clean voice gets much more of both than the distorted one, where room would smear
// the chugs. Not a realistic amp or room: the aim is a clean sound that is pleasant to hear. All values PRAXIS.
// prepare() allocates; reset(), set...() and process() do not.
class Space
{
public:
    void prepare (double sampleRate);
    void reset();                                          // silent at once
    void set (float amount, bool clean, double bpm);
    void process (float* mono, int numSamples);            // in place

private:
    void processBlock (float* mono, int numSamples);

    double sampleRate_ = 44100.0;
    std::vector<float> delay_;
    int write_ = 0, delaySamples_ = 1;
    float delayMix_ = 0.0f, feedback_ = 0.0f, damp_ = 0.0f, dampState_ = 0.0f, reverbMix_ = 0.0f;
    std::vector<float> wet_;                               // reverb input and output of one internal block
    float amount_ = -1.0f;
    bool clean_ = false;
    double bpm_ = 0.0;
    juce::Reverb reverb_;
};
} // namespace riffapp
