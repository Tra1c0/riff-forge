#pragma once

#include "audio/Biquad.h"
#include "audio/StringVoice.h"

#include <array>
#include <cstdint>
#include <memory>
#include <vector>

namespace juce::dsp
{
template <typename SampleType> class Oversampling;
}

namespace riffapp
{
// drive, tone, level each 0..1. clean: the clean voice (little gain, soft saturation, open low-pass) instead of distortion.
enum class ToneMode { Auto, Distorted, Clean };
struct GuitarSound { float drive = 0.6f; float tone = 0.5f; float level = 0.8f; bool clean = false; };

// One StringVoice per string, then: high-pass 90 Hz -> gain 1 + drive * 60 ->
// tanh (4x oversampled) -> low-pass 2500 + tone * 4500 Hz -> level -> soft limit.
// Clean: high-pass 70 Hz -> gain 1 + drive * 2 -> tanh (oversampled) / gain -> low-pass 4000 + tone * 8000 Hz.
// All sound parameters are PRAXIS.
class GuitarSynth
{
public:
    GuitarSynth();
    ~GuitarSynth();
    GuitarSynth (const GuitarSynth&) = delete;
    GuitarSynth& operator= (const GuitarSynth&) = delete;

    void prepare (double sampleRate, int strings);          // 6..8 voices, one per string
    void setSound (const GuitarSound&);
    void reset();                                            // silent at once, as after prepare(); no allocation
    void resetNoise();                                       // restarts the per-note noise counter
    void noteOn (int string, int midi, int velocity, bool palmMute, bool dead, bool harmonic = false);
    void noteOff (int string);
    void allOff();
    void render (float* mono, int numSamples);               // overwrites

    static constexpr int kMaxStrings = 8;

private:
    void updateFilters();
    void renderChunk (float* mono, int numSamples);

    double sampleRate_ = 44100.0;
    int strings_ = 6;
    std::array<StringVoice, kMaxStrings> voices_;
    GuitarSound sound_;
    std::uint64_t noiseCounter_ = 0;

    Biquad highPass_, lowPass_;
    std::unique_ptr<juce::dsp::Oversampling<float>> oversampling_;
    std::vector<float> chunk_;
};
} // namespace riffapp
