#pragma once

#include "PluginProcessor.h"

#include <array>

class GainReductionMeter : public juce::Component
{
public:
    void setReductionDb(float newReductionDb);
    void paint(juce::Graphics& graphics) override;

private:
    float reductionDb = 0.0f;
    static constexpr float fullScaleDb = 36.0f;
};

class PeakGuardLookAndFeel : public juce::LookAndFeel_V4
{
public:
    juce::Font getTextButtonFont(juce::TextButton&, int buttonHeight) override;
    void drawButtonBackground(juce::Graphics& graphics,
                              juce::Button& button,
                              const juce::Colour& fillColour,
                              bool shouldDrawButtonAsHighlighted,
                              bool shouldDrawButtonAsDown) override;
    void drawLinearSlider(juce::Graphics& graphics,
                          int x,
                          int y,
                          int width,
                          int height,
                          float sliderPos,
                          float minSliderPos,
                          float maxSliderPos,
                          juce::Slider::SliderStyle style,
                          juce::Slider& slider) override;
};

class PeakGuardAudioProcessorEditor : public juce::AudioProcessorEditor,
                                      private juce::Timer
{
public:
    explicit PeakGuardAudioProcessorEditor(PeakGuardAudioProcessor&);
    ~PeakGuardAudioProcessorEditor() override;

    void paint(juce::Graphics& graphics) override;
    void resized() override;

private:
    void timerCallback() override;
    void updateCeilingReadout();
    void updateMeters();
    void updatePresetControls();
    void selectPreset(int index);
    static void setLabelText(juce::Label& label, const juce::String& text);

    PeakGuardAudioProcessor& processor;
    PeakGuardLookAndFeel lookAndFeel;

    juce::Label title;
    juce::Label presetCaption;
    std::array<juce::TextButton, peakguard::limiterPresetCount> presetButtons;
    juce::Label presetSummary;
    juce::Label ceilingCaption;
    juce::Label ceilingValue;
    juce::Slider ceilingSlider;
    juce::Label inputPeakCaption;
    juce::Label inputPeakValue;
    juce::Label reductionCaption;
    juce::Label reductionValue;
    GainReductionMeter reductionMeter;

    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> ceilingAttachment;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PeakGuardAudioProcessorEditor)
};
