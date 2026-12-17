#include "parameters/PluginParameters.h"

#include "dsp/DspDefaults.h"

namespace peakguard
{

juce::AudioProcessorValueTreeState::ParameterLayout PluginParameters::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    layout.add(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID { ceilingId, 1 },
        "Output Ceiling",
        juce::NormalisableRange<float>(DspDefaults::minCeilingDb, DspDefaults::maxCeilingDb, 0.01f),
        DspDefaults::ceilingDb,
        juce::AudioParameterFloatAttributes().withLabel("dBFS")));

    juce::StringArray presetNames;
    for (const auto& preset : limiterPresets)
        presetNames.add(preset.name);

    layout.add(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID { presetId, 1 },
        "Preset",
        presetNames,
        0));

    return layout;
}

} // namespace peakguard
