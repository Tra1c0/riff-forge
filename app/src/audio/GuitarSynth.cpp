#include "audio/GuitarSynth.h"

#include "audio/SoftLimit.h"

#include <juce_dsp/juce_dsp.h>

#include <algorithm>
#include <cmath>

namespace riffapp
{
namespace
{
// Sound parameters, all PRAXIS (phase 6 plan, P6.2).
constexpr double kLowestHz = 25.0;           // below the lowest string of a drop-tuned 8-string
constexpr double kHighPassHz = 90.0;
constexpr double kButterworthQ = 0.7071067811865476;
constexpr float kMaxGain = 60.0f;
constexpr double kToneLowHz = 2500.0, kToneRangeHz = 4500.0;
constexpr double kCleanHighPassHz = 70.0;
constexpr float kCleanMaxGain = 2.0f;
constexpr float kCleanLevel = 3.0f;          // brings the clean voice near the loudness of the distorted one
constexpr double kCleanToneLowHz = 4000.0, kCleanToneRangeHz = 8000.0;
constexpr int kChunk = 256;                  // internal block, keeps the oversampler buffers fixed
constexpr std::size_t kOversamplingFactorLog2 = 2;   // 2^2 = 4x around tanh
} // namespace

GuitarSynth::GuitarSynth() = default;
GuitarSynth::~GuitarSynth() = default;

void GuitarSynth::prepare (double sampleRate, int strings)
{
    sampleRate_ = sampleRate > 0.0 ? sampleRate : 44100.0;
    strings_ = std::clamp (strings, 6, kMaxStrings);
    for (auto& v : voices_)
        v.prepare (sampleRate_, kLowestHz);

    // Checked in juce_dsp/processors/juce_Oversampling.h (JUCE 9.0.7): the
    // constructor (numChannels, factor as power of two, FilterType, isMaxQuality),
    // initProcessing (max block), processSamplesUp / processSamplesDown on mono
    // AudioBlocks are enough for one mono stage.
    oversampling_ = std::make_unique<juce::dsp::Oversampling<float>> (
        1, kOversamplingFactorLog2, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, false);
    oversampling_->initProcessing ((std::size_t) kChunk);
    oversampling_->reset();
    chunk_.assign ((std::size_t) kChunk, 0.0f);

    highPass_.reset();
    lowPass_.reset();
    updateFilters();
    noiseCounter_ = 0;
}

void GuitarSynth::reset()
{
    for (auto& v : voices_)
        v.reset();
    highPass_.reset();
    lowPass_.reset();
    if (oversampling_ != nullptr)
        oversampling_->reset();
    noiseCounter_ = 0;
}

void GuitarSynth::updateFilters()
{
    highPass_.set (Biquad::Type::HighPass, sampleRate_, sound_.clean ? kCleanHighPassHz : kHighPassHz, kButterworthQ);
    const double cutoff = sound_.clean ? kCleanToneLowHz + double (sound_.tone) * kCleanToneRangeHz
                                       : kToneLowHz + double (sound_.tone) * kToneRangeHz;
    lowPass_.set (Biquad::Type::LowPass, sampleRate_, std::min (cutoff, 0.45 * sampleRate_), kButterworthQ);
}

void GuitarSynth::setSound (const GuitarSound& s)
{
    sound_.drive = std::clamp (s.drive, 0.0f, 1.0f);
    sound_.tone = std::clamp (s.tone, 0.0f, 1.0f);
    sound_.level = std::clamp (s.level, 0.0f, 1.0f);
    sound_.clean = s.clean;
    updateFilters();
}

void GuitarSynth::resetNoise() { noiseCounter_ = 0; }

void GuitarSynth::noteOn (int string, int midi, int velocity, bool palmMute, bool dead, bool harmonic)
{
    if (string < 0 || string >= strings_)
        return;
    const double hz = 440.0 * std::pow (2.0, (midi - 69) / 12.0);
    const float vel = std::clamp (velocity, 0, 127) / 127.0f;
    voices_[(std::size_t) string].noteOn (hz, vel, palmMute, dead, ++noiseCounter_, harmonic);
}

void GuitarSynth::noteOff (int string)
{
    if (string < 0 || string >= strings_)
        return;
    voices_[(std::size_t) string].noteOff();
}

void GuitarSynth::allOff()
{
    for (auto& v : voices_)
        v.noteOff();
}

void GuitarSynth::render (float* mono, int numSamples)
{
    if (mono == nullptr || numSamples <= 0)
        return;
    if (oversampling_ == nullptr)
    {
        std::fill (mono, mono + numSamples, 0.0f);
        return;
    }
    for (int done = 0; done < numSamples; done += kChunk)
        renderChunk (mono + done, std::min (kChunk, numSamples - done));
}

void GuitarSynth::renderChunk (float* mono, int numSamples)
{
    const float gain = 1.0f + sound_.drive * (sound_.clean ? kCleanMaxGain : kMaxGain);
    // Clean: tanh only rounds off the loudest peaks; dividing by the gain keeps the level of soft notes.
    const float makeUp = sound_.clean ? kCleanLevel / gain : 1.0f;

    for (int i = 0; i < numSamples; ++i)
    {
        float sum = 0.0f;
        for (int s = 0; s < strings_; ++s)
            sum += voices_[(std::size_t) s].tick();
        chunk_[(std::size_t) i] = highPass_.process (sum) * gain;
    }

    float* channels[] = { chunk_.data() };
    juce::dsp::AudioBlock<float> block (channels, 1, (std::size_t) numSamples);
    auto up = oversampling_->processSamplesUp (juce::dsp::AudioBlock<const float> (block));
    float* upData = up.getChannelPointer (0);
    for (std::size_t i = 0; i < up.getNumSamples(); ++i)
        upData[i] = std::tanh (upData[i]);
    oversampling_->processSamplesDown (block);

    for (int i = 0; i < numSamples; ++i)
        mono[i] = softLimit (lowPass_.process (chunk_[(std::size_t) i]) * makeUp * sound_.level);
}
} // namespace riffapp
