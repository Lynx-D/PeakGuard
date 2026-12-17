#include "dsp/Limiter.h"

#include <algorithm>
#include <cmath>

namespace peakguard
{

float Limiter::sanitize(float sample) noexcept
{
    return std::isfinite(sample) ? sample : 0.0f;
}

void Limiter::prepare(double newSampleRate, int maximumBlockSize, int channels)
{
    juce::ignoreUnused(maximumBlockSize);

    sampleRate = std::max(1.0, newSampleRate);
    numChannels = std::clamp(channels, 1, 2);

    const int detectorLatency = Oversampler::latencySamples;
    const int maxLookaheadSamples = std::max(1, static_cast<int>(std::lround(sampleRate * static_cast<double>(maximumLookaheadMs()) / 1000.0)));
    const int maxLatencySamples = maxLookaheadSamples + detectorLatency;

    oversampler.prepare(numChannels);
    peakDetector.prepare((maxLookaheadSamples + 1) * Oversampler::factor);
    lookahead.prepare(numChannels, maxLatencySamples);

    envelope.prepare(sampleRate);

    const float existingDb = ceilingInitialised
                                 ? juce::Decibels::gainToDecibels(ceilingLinear.getTargetValue(), DspDefaults::ceilingDb)
                                 : DspDefaults::ceilingDb;
    ceilingLinear.reset(sampleRate, DspDefaults::ceilingSmoothingSeconds);
    ceilingLinear.setCurrentAndTargetValue(juce::Decibels::decibelsToGain(existingDb));
    ceilingInitialised = true;
    headroomLinear = juce::Decibels::decibelsToGain(-DspDefaults::limitingHeadroomDb);

    prepared = true;
    activePreset = -1;
    setPresetIndex(pendingPreset);
    reset();
}

void Limiter::reset()
{
    oversampler.reset();
    peakDetector.reset();
    lookahead.reset();
    envelope.reset();
    blockInputPeak = 0.0f;
    blockMinimumGain = 1.0f;
}

void Limiter::setPresetIndex(int index)
{
    index = std::clamp(index, 0, limiterPresetCount - 1);
    pendingPreset = index;
    if (!prepared || index == activePreset)
        return;

    activePreset = index;
    const auto& preset = limiterPresets[index];
    const int lookaheadSamples = std::max(1, static_cast<int>(std::lround(sampleRate * static_cast<double>(preset.lookaheadMs) / 1000.0)));
    const int detectorLatency = Oversampler::latencySamples;

    // The audio delay matches the detector group delay plus the preset lookahead.
    // The peak window covers the sample currently leaving that delay.
    latencySamples = lookaheadSamples + detectorLatency;
    lookahead.setDelaySamples(latencySamples);
    peakDetector.setWindowSamples((lookaheadSamples + 1) * Oversampler::factor);
    envelope.setAttackMs(preset.attackMs);
    envelope.setReleaseMs(preset.releaseMs);
}

void Limiter::setReleaseMs(float releaseMs)
{
    envelope.setReleaseMs(releaseMs);
}

void Limiter::setCeilingDb(float ceilingDb, bool smooth)
{
    const float clamped = std::clamp(ceilingDb, DspDefaults::minCeilingDb, DspDefaults::maxCeilingDb);
    const float linear = juce::Decibels::decibelsToGain(clamped);
    if (!ceilingInitialised || !smooth)
        ceilingLinear.setCurrentAndTargetValue(linear);
    else
        ceilingLinear.setTargetValue(linear);
    ceilingInitialised = true;
}

void Limiter::process(juce::AudioBuffer<float>& buffer)
{
    const int availableChannels = buffer.getNumChannels();
    const int sampleCount = buffer.getNumSamples();
    const int channels = std::min(availableChannels, numChannels);

    blockInputPeak = 0.0f;
    blockMinimumGain = 1.0f;

    if (!prepared || channels <= 0 || sampleCount <= 0)
        return;

    float* data[2] = { nullptr, nullptr };
    for (int channel = 0; channel < channels; ++channel)
        data[channel] = buffer.getWritePointer(channel);

    for (int index = 0; index < sampleCount; ++index)
    {
        float frame[2] = { 0.0f, 0.0f };
        for (int channel = 0; channel < channels; ++channel)
        {
            frame[channel] = sanitize(data[channel][index]);
            blockInputPeak = std::max(blockInputPeak, std::abs(frame[channel]));
        }

        float upsampled[Oversampler::factor];
        oversampler.processFrame(frame, channels, upsampled);

        float detected = 0.0f;
        for (float magnitude : upsampled)
            detected = std::max(detected, peakDetector.push(magnitude));

        const float ceiling = ceilingLinear.getNextValue();
        float target = 1.0f;
        if (detected > ceiling * DspDefaults::detectionTolerance && detected > 1.0e-12f)
            target = (ceiling * headroomLinear) / detected;

        const float gain = std::min(1.0f, envelope.process(target));
        blockMinimumGain = std::min(blockMinimumGain, gain);

        float delayed[2] = { 0.0f, 0.0f };
        lookahead.pushFrame(frame, delayed, channels);

        for (int channel = 0; channel < channels; ++channel)
            data[channel][index] = delayed[channel] * gain;
    }
}

} // namespace peakguard
