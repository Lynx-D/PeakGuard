#include "PluginEditor.h"

#include <algorithm>
#include <cmath>

namespace
{
const juce::Colour backgroundColour { 0xff1b1e24 };
const juce::Colour textColour { 0xffe6e8eb };
const juce::Colour mutedColour { 0xff8e98a3 };
const juce::Colour accentColour { 0xff9aabbe };
const juce::Colour meterColour { 0xffb7a48a };
const juce::Colour trackColour { 0xff2c3138 };
const juce::Colour thumbColour { 0xffe6e8eb };
} // namespace

void GainReductionMeter::setReductionDb(float newReductionDb)
{
    const float clamped = std::clamp(newReductionDb, 0.0f, fullScaleDb);
    if (std::abs(clamped - reductionDb) < 0.05f)
        return;
    reductionDb = clamped;
    repaint();
}

void GainReductionMeter::paint(juce::Graphics& graphics)
{
    const auto bounds = getLocalBounds().toFloat();
    graphics.setColour(trackColour);
    graphics.fillRoundedRectangle(bounds, 3.0f);

    const float proportion = reductionDb / fullScaleDb;
    if (proportion > 0.0f)
    {
        graphics.setColour(meterColour);
        graphics.fillRoundedRectangle(bounds.withWidth(bounds.getWidth() * proportion), 3.0f);
    }
}

juce::Font PeakGuardLookAndFeel::getTextButtonFont(juce::TextButton&, int)
{
    return juce::Font(juce::FontOptions(12.5f));
}

void PeakGuardLookAndFeel::drawButtonBackground(juce::Graphics& graphics,
                                                juce::Button& button,
                                                const juce::Colour& fillColour,
                                                bool shouldDrawButtonAsHighlighted,
                                                bool shouldDrawButtonAsDown)
{
    juce::ignoreUnused(shouldDrawButtonAsHighlighted);
    auto colour = fillColour;
    if (shouldDrawButtonAsDown)
        colour = colour.brighter(0.12f);

    graphics.setColour(colour);
    graphics.fillRoundedRectangle(button.getLocalBounds().toFloat().reduced(0.5f), 4.0f);
}

void PeakGuardLookAndFeel::drawLinearSlider(juce::Graphics& graphics,
                                            int x,
                                            int y,
                                            int width,
                                            int height,
                                            float sliderPos,
                                            float minSliderPos,
                                            float maxSliderPos,
                                            juce::Slider::SliderStyle style,
                                            juce::Slider& slider)
{
    juce::ignoreUnused(minSliderPos, maxSliderPos);

    if (style != juce::Slider::LinearHorizontal)
    {
        LookAndFeel_V4::drawLinearSlider(graphics, x, y, width, height, sliderPos, minSliderPos, maxSliderPos, style, slider);
        return;
    }

    const auto track = juce::Rectangle<float>(static_cast<float>(x),
                                              static_cast<float>(y) + static_cast<float>(height) * 0.42f,
                                              static_cast<float>(width),
                                              std::max(4.0f, static_cast<float>(height) * 0.16f));
    graphics.setColour(slider.findColour(juce::Slider::backgroundColourId));
    graphics.fillRoundedRectangle(track, 2.0f);

    const float filledWidth = std::clamp(sliderPos - static_cast<float>(x), 0.0f, static_cast<float>(width));
    graphics.setColour(slider.findColour(juce::Slider::trackColourId));
    graphics.fillRoundedRectangle(track.withWidth(filledWidth), 2.0f);

    const float thumbSize = std::min(16.0f, static_cast<float>(height) * 0.62f);
    graphics.setColour(slider.findColour(juce::Slider::thumbColourId));
    graphics.fillEllipse(sliderPos - thumbSize * 0.5f,
                         static_cast<float>(y) + (static_cast<float>(height) - thumbSize) * 0.5f,
                         thumbSize,
                         thumbSize);
}

PeakGuardAudioProcessorEditor::PeakGuardAudioProcessorEditor(PeakGuardAudioProcessor& processorIn)
    : AudioProcessorEditor(processorIn),
      processor(processorIn)
{
    setLookAndFeel(&lookAndFeel);
    setOpaque(true);
    setResizable(false, false);
    setSize(400, 300);

    title.setText("PeakGuard", juce::dontSendNotification);
    title.setFont(juce::Font(juce::FontOptions(22.0f).withStyle("Bold")));
    title.setColour(juce::Label::textColourId, textColour);
    title.setJustificationType(juce::Justification::centredLeft);
    addAndMakeVisible(title);

    presetCaption.setText("Preset", juce::dontSendNotification);
    presetCaption.setFont(juce::Font(juce::FontOptions(13.0f)));
    presetCaption.setColour(juce::Label::textColourId, mutedColour);
    presetCaption.setJustificationType(juce::Justification::centredLeft);
    addAndMakeVisible(presetCaption);

    for (int index = 0; index < peakguard::limiterPresetCount; ++index)
    {
        auto& button = presetButtons[static_cast<std::size_t>(index)];
        button.setButtonText(peakguard::limiterPresets[index].name);
        button.setClickingTogglesState(false);
        button.setColour(juce::TextButton::buttonColourId, trackColour);
        button.setColour(juce::TextButton::buttonOnColourId, accentColour);
        button.setColour(juce::TextButton::textColourOffId, mutedColour);
        button.setColour(juce::TextButton::textColourOnId, backgroundColour);
        button.onClick = [this, index] { selectPreset(index); };
        addAndMakeVisible(button);
    }

    presetSummary.setFont(juce::Font(juce::FontOptions(12.0f)));
    presetSummary.setColour(juce::Label::textColourId, mutedColour);
    presetSummary.setJustificationType(juce::Justification::centredLeft);
    addAndMakeVisible(presetSummary);

    ceilingCaption.setText("Output Ceiling", juce::dontSendNotification);
    ceilingCaption.setFont(juce::Font(juce::FontOptions(13.0f)));
    ceilingCaption.setColour(juce::Label::textColourId, mutedColour);
    ceilingCaption.setJustificationType(juce::Justification::centredLeft);
    addAndMakeVisible(ceilingCaption);

    ceilingValue.setFont(juce::Font(juce::FontOptions(28.0f)));
    ceilingValue.setColour(juce::Label::textColourId, textColour);
    ceilingValue.setJustificationType(juce::Justification::centredLeft);
    addAndMakeVisible(ceilingValue);

    ceilingSlider.setSliderStyle(juce::Slider::LinearHorizontal);
    ceilingSlider.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
    ceilingSlider.setColour(juce::Slider::backgroundColourId, trackColour);
    ceilingSlider.setColour(juce::Slider::trackColourId, accentColour);
    ceilingSlider.setColour(juce::Slider::thumbColourId, thumbColour);
    ceilingSlider.setDoubleClickReturnValue(true, peakguard::DspDefaults::ceilingDb);
    ceilingSlider.onValueChange = [this] { updateCeilingReadout(); };
    addAndMakeVisible(ceilingSlider);

    ceilingAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
        processor.getApvts(), peakguard::PluginParameters::ceilingId, ceilingSlider);

    inputPeakCaption.setText("Input Peak", juce::dontSendNotification);
    inputPeakCaption.setFont(juce::Font(juce::FontOptions(13.0f)));
    inputPeakCaption.setColour(juce::Label::textColourId, mutedColour);
    addAndMakeVisible(inputPeakCaption);

    inputPeakValue.setFont(juce::Font(juce::FontOptions(15.0f)));
    inputPeakValue.setColour(juce::Label::textColourId, textColour);
    inputPeakValue.setJustificationType(juce::Justification::centredRight);
    addAndMakeVisible(inputPeakValue);

    reductionCaption.setText("Gain Reduction", juce::dontSendNotification);
    reductionCaption.setFont(juce::Font(juce::FontOptions(13.0f)));
    reductionCaption.setColour(juce::Label::textColourId, mutedColour);
    addAndMakeVisible(reductionCaption);

    reductionValue.setFont(juce::Font(juce::FontOptions(15.0f)));
    reductionValue.setColour(juce::Label::textColourId, textColour);
    reductionValue.setJustificationType(juce::Justification::centredRight);
    addAndMakeVisible(reductionValue);

    addAndMakeVisible(reductionMeter);

    updateCeilingReadout();
    updatePresetControls();
    updateMeters();
    startTimerHz(30);
}

PeakGuardAudioProcessorEditor::~PeakGuardAudioProcessorEditor()
{
    setLookAndFeel(nullptr);
}

void PeakGuardAudioProcessorEditor::paint(juce::Graphics& graphics)
{
    graphics.fillAll(backgroundColour);
}

void PeakGuardAudioProcessorEditor::resized()
{
    auto area = getLocalBounds().reduced(20, 14);
    title.setBounds(area.removeFromTop(28));
    area.removeFromTop(6);

    presetCaption.setBounds(area.removeFromTop(16));
    auto buttonRow = area.removeFromTop(26);
    constexpr int buttonGap = 6;
    const int buttonWidth = (buttonRow.getWidth() - buttonGap * (peakguard::limiterPresetCount - 1)) / peakguard::limiterPresetCount;
    for (int index = 0; index < peakguard::limiterPresetCount; ++index)
    {
        presetButtons[static_cast<std::size_t>(index)].setBounds(buttonRow.removeFromLeft(buttonWidth));
        if (index + 1 < peakguard::limiterPresetCount)
            buttonRow.removeFromLeft(buttonGap);
    }
    area.removeFromTop(2);
    presetSummary.setBounds(area.removeFromTop(16));
    area.removeFromTop(8);

    ceilingCaption.setBounds(area.removeFromTop(16));
    ceilingValue.setBounds(area.removeFromTop(30));
    area.removeFromTop(2);
    ceilingSlider.setBounds(area.removeFromTop(24));
    area.removeFromTop(10);

    auto inputRow = area.removeFromTop(20);
    inputPeakCaption.setBounds(inputRow.removeFromLeft(160));
    inputPeakValue.setBounds(inputRow);
    area.removeFromTop(4);

    auto reductionRow = area.removeFromTop(20);
    reductionCaption.setBounds(reductionRow.removeFromLeft(160));
    reductionValue.setBounds(reductionRow);
    area.removeFromTop(6);
    reductionMeter.setBounds(area.removeFromTop(12));
}

void PeakGuardAudioProcessorEditor::timerCallback()
{
    updateCeilingReadout();
    updatePresetControls();
    updateMeters();
}

void PeakGuardAudioProcessorEditor::updateCeilingReadout()
{
    setLabelText(ceilingValue, juce::String(ceilingSlider.getValue(), 1) + " dBFS");
}

void PeakGuardAudioProcessorEditor::selectPreset(int index)
{
    index = std::clamp(index, 0, peakguard::limiterPresetCount - 1);
    if (auto* parameter = processor.getApvts().getParameter(peakguard::PluginParameters::presetId))
        parameter->setValueNotifyingHost(parameter->convertTo0to1(static_cast<float>(index)));
    updatePresetControls();
}

void PeakGuardAudioProcessorEditor::updatePresetControls()
{
    const auto* raw = processor.getApvts().getRawParameterValue(peakguard::PluginParameters::presetId);
    int index = raw != nullptr ? static_cast<int>(std::lround(raw->load())) : 0;
    index = std::clamp(index, 0, peakguard::limiterPresetCount - 1);

    for (int buttonIndex = 0; buttonIndex < peakguard::limiterPresetCount; ++buttonIndex)
        presetButtons[static_cast<std::size_t>(buttonIndex)].setToggleState(buttonIndex == index, juce::dontSendNotification);

    setLabelText(presetSummary, peakguard::limiterPresets[index].summary);
}

void PeakGuardAudioProcessorEditor::updateMeters()
{
    const float inputDb = processor.getInputPeakDb();
    if (inputDb <= -80.0f)
        setLabelText(inputPeakValue, "-inf");
    else
        setLabelText(inputPeakValue, juce::String(inputDb, 1) + " dBFS");

    const float reductionDb = std::max(0.0f, processor.getGainReductionDb());
    setLabelText(reductionValue, juce::String(reductionDb, 1) + " dB");
    reductionMeter.setReductionDb(reductionDb);
}

void PeakGuardAudioProcessorEditor::setLabelText(juce::Label& label, const juce::String& text)
{
    if (label.getText() != text)
        label.setText(text, juce::dontSendNotification);
}
