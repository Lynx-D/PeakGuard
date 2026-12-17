#pragma once

#include "dsp/Limiter.h"
#include "parameters/PluginParameters.h"

#include <juce_audio_processors/juce_audio_processors.h>

#include <atomic>

class PeakGuardAudioProcessor : public juce::AudioProcessor
{
public:
    PeakGuardAudioProcessor();
    ~PeakGuardAudioProcessor() override = default;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;

    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    void processBlock(juce::AudioBuffer<double>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "PeakGuard"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}

    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState& getApvts() noexcept { return apvts; }
    const juce::AudioProcessorValueTreeState& getApvts() const noexcept { return apvts; }

    float getInputPeakDb() const noexcept { return inputPeakDb.load(std::memory_order_relaxed); }
    float getGainReductionDb() const noexcept { return gainReductionDb.load(std::memory_order_relaxed); }

private:
    float readCeilingDb() const;
    int readPresetIndex() const;
    void updateMeters(int sampleCount);

    peakguard::Limiter limiter;
    juce::AudioProcessorValueTreeState apvts;
    juce::AudioBuffer<float> floatScratch;

    double currentSampleRate = 48000.0;
    int preparedBlockSize = 0;
    int preparedChannels = 0;

    float heldInputPeak = 0.0f;
    float heldGainReductionDb = 0.0f;
    std::atomic<float> inputPeakDb { -120.0f };
    std::atomic<float> gainReductionDb { 0.0f };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PeakGuardAudioProcessor)
};
