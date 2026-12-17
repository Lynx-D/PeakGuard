#include "PluginProcessor.h"
#include "PluginEditor.h"

#include <algorithm>
#include <cmath>

PeakGuardAudioProcessor::PeakGuardAudioProcessor()
    : AudioProcessor(BusesProperties()
                         .withInput("Input", juce::AudioChannelSet::stereo(), true)
                         .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "PARAMETERS", peakguard::PluginParameters::createLayout())
{
}

void PeakGuardAudioProcessor::prepareToPlay(double sampleRate, int samplesPerBlock)
{
    currentSampleRate = sampleRate > 0.0 ? sampleRate : 48000.0;
    preparedChannels = std::max(1, getTotalNumOutputChannels());
    preparedBlockSize = std::max(1, samplesPerBlock);
    floatScratch.setSize(preparedChannels, preparedBlockSize, false, false, true);

    limiter.prepare(currentSampleRate, preparedBlockSize, preparedChannels);
    limiter.setPresetIndex(readPresetIndex());
    limiter.setCeilingDb(readCeilingDb(), false);
    setLatencySamples(limiter.getLatencySamples());
}

void PeakGuardAudioProcessor::releaseResources()
{
    limiter.reset();
}

bool PeakGuardAudioProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const
{
    const auto& input = layouts.getMainInputChannelSet();
    const auto& output = layouts.getMainOutputChannelSet();
    if (input != output)
        return false;

    return input == juce::AudioChannelSet::mono() || input == juce::AudioChannelSet::stereo();
}

float PeakGuardAudioProcessor::readCeilingDb() const
{
    const auto* raw = apvts.getRawParameterValue(peakguard::PluginParameters::ceilingId);
    const float value = raw != nullptr ? raw->load() : peakguard::DspDefaults::ceilingDb;
    return std::clamp(value, peakguard::DspDefaults::minCeilingDb, peakguard::DspDefaults::maxCeilingDb);
}

int PeakGuardAudioProcessor::readPresetIndex() const
{
    const auto* raw = apvts.getRawParameterValue(peakguard::PluginParameters::presetId);
    const int index = raw != nullptr ? static_cast<int>(std::lround(raw->load())) : 0;
    return std::clamp(index, 0, peakguard::limiterPresetCount - 1);
}

void PeakGuardAudioProcessor::updateMeters(int sampleCount)
{
    const float blockSeconds = static_cast<float>(sampleCount) / static_cast<float>(currentSampleRate);
    const float inputDecay = std::exp(-blockSeconds / 0.8f);
    heldInputPeak = std::max(limiter.getBlockInputPeak(), heldInputPeak * inputDecay);
    inputPeakDb.store(juce::Decibels::gainToDecibels(heldInputPeak, -120.0f), std::memory_order_relaxed);

    const float reductionDb = limiter.getBlockGainReductionDb();
    heldGainReductionDb = std::max(0.0f, std::max(reductionDb, heldGainReductionDb - 12.0f * blockSeconds));
    gainReductionDb.store(heldGainReductionDb, std::memory_order_relaxed);
}

void PeakGuardAudioProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    midi.clear();

    if (preparedBlockSize <= 0)
        return;

    limiter.setPresetIndex(readPresetIndex());
    setLatencySamples(limiter.getLatencySamples());
    limiter.setCeilingDb(readCeilingDb(), true);
    limiter.process(buffer);
    updateMeters(buffer.getNumSamples());
}

void PeakGuardAudioProcessor::processBlock(juce::AudioBuffer<double>& buffer, juce::MidiBuffer& midi)
{
    midi.clear();

    const int channels = std::min(buffer.getNumChannels(), floatScratch.getNumChannels());
    const int sampleCount = buffer.getNumSamples();
    if (channels <= 0 || sampleCount <= 0 || preparedBlockSize <= 0)
        return;

    int offset = 0;
    while (offset < sampleCount)
    {
        const int count = std::min(preparedBlockSize, sampleCount - offset);
        float* pointers[2] = { nullptr, nullptr };
        for (int channel = 0; channel < channels; ++channel)
            pointers[channel] = floatScratch.getWritePointer(channel);

        for (int channel = 0; channel < channels; ++channel)
        {
            const double* source = buffer.getReadPointer(channel, offset);
            float* destination = pointers[channel];
            for (int index = 0; index < count; ++index)
                destination[index] = static_cast<float>(source[index]);
        }

        juce::AudioBuffer<float> view(pointers, channels, count);
        processBlock(view, midi);

        for (int channel = 0; channel < channels; ++channel)
        {
            double* destination = buffer.getWritePointer(channel, offset);
            const float* source = pointers[channel];
            for (int index = 0; index < count; ++index)
                destination[index] = static_cast<double>(source[index]);
        }

        offset += count;
    }
}

juce::AudioProcessorEditor* PeakGuardAudioProcessor::createEditor()
{
    return new PeakGuardAudioProcessorEditor(*this);
}

void PeakGuardAudioProcessor::getStateInformation(juce::MemoryBlock& destData)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary(*xml, destData);
}

void PeakGuardAudioProcessor::setStateInformation(const void* data, int sizeInBytes)
{
    if (data == nullptr || sizeInBytes <= 0)
        return;

    if (auto xml = getXmlFromBinary(data, sizeInBytes))
    {
        if (xml->hasTagName(apvts.state.getType()))
            apvts.replaceState(juce::ValueTree::fromXml(*xml));
    }

    const float clamped = readCeilingDb();
    const auto* raw = apvts.getRawParameterValue(peakguard::PluginParameters::ceilingId);
    if (raw != nullptr && raw->load() != clamped)
    {
        if (auto* parameter = apvts.getParameter(peakguard::PluginParameters::ceilingId))
            parameter->setValueNotifyingHost(parameter->convertTo0to1(clamped));
    }

    limiter.setPresetIndex(readPresetIndex());
    limiter.setCeilingDb(clamped, true);
    setLatencySamples(limiter.getLatencySamples());
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new PeakGuardAudioProcessor();
}
