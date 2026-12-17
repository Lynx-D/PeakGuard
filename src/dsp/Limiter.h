#pragma once

#include "dsp/DspDefaults.h"
#include "dsp/GainEnvelope.h"
#include "dsp/LookaheadBuffer.h"
#include "dsp/Oversampler.h"
#include "dsp/PeakDetector.h"

#include <juce_audio_basics/juce_audio_basics.h>

namespace peakguard
{

// Lookahead brickwall limiter.
// Audio below the ceiling is delayed and multiplied by exactly 1.
// Audio above the ceiling is attenuated. Gain never exceeds unity.
class Limiter
{
public:
    void prepare(double sampleRate, int maximumBlockSize, int numChannels);
    void reset();

    // smooth == false snaps the ceiling so tests and prepareToPlay start from a known value.
    void setCeilingDb(float ceilingDb, bool smooth);
    // Selects lookahead, attack and release. Safe to call from the audio thread after prepare().
    void setPresetIndex(int index);
    // Test and internal control. Not an automatable plugin parameter.
    void setReleaseMs(float releaseMs);

    void process(juce::AudioBuffer<float>& buffer);

    int getLatencySamples() const noexcept { return latencySamples; }
    float getCurrentGain() const noexcept { return envelope.getCurrentGain(); }
    float getBlockInputPeak() const noexcept { return blockInputPeak; }
    float getBlockMinimumGain() const noexcept { return blockMinimumGain; }

    float getBlockGainReductionDb() const
    {
        if (blockMinimumGain >= 1.0f)
            return 0.0f;
        return -juce::Decibels::gainToDecibels(blockMinimumGain, -120.0f);
    }

private:
    static float sanitize(float sample) noexcept;

    Oversampler oversampler;
    PeakDetector peakDetector;
    LookaheadBuffer lookahead;
    GainEnvelope envelope;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Multiplicative> ceilingLinear;

    double sampleRate = 48000.0;
    int numChannels = 0;
    int latencySamples = 0;
    int pendingPreset = 0;
    int activePreset = -1;
    bool prepared = false;
    bool ceilingInitialised = false;
    float blockInputPeak = 0.0f;
    float blockMinimumGain = 1.0f;
    float headroomLinear = 1.0f;
};

} // namespace peakguard
