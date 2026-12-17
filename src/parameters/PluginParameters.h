#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

namespace peakguard
{

struct PluginParameters
{
    static constexpr auto ceilingId = "ceiling";
    static constexpr auto presetId = "preset";

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
};

} // namespace peakguard
