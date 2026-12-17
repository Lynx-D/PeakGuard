#include "PluginProcessor.h"

#include "dsp/DspDefaults.h"
#include "dsp/Oversampler.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <memory>

namespace
{

void ensureJuce()
{
    // Leak the library lifetime on purpose. Destroying it from a function-local
    // static races JUCE's own shutdown and corrupts the heap on exit.
    static auto* initialiser = new juce::ScopedJuceInitialiser_GUI();
    (void) initialiser;
}

class StateProbe : public PeakGuardAudioProcessor
{
public:
    void writeXml(const juce::XmlElement& xml, juce::MemoryBlock& destination)
    {
        copyXmlToBinary(xml, destination);
    }

    std::unique_ptr<juce::XmlElement> readXml(const void* data, int size) const
    {
        return getXmlFromBinary(data, size);
    }
};

juce::TextButton* findButton(juce::Component& root, const juce::String& text)
{
    if (auto* button = dynamic_cast<juce::TextButton*>(&root))
        if (button->getButtonText() == text)
            return button;

    for (int index = 0; index < root.getNumChildComponents(); ++index)
        if (auto* found = findButton(*root.getChildComponent(index), text))
            return found;

    return nullptr;
}

juce::Slider* findSlider(juce::Component& root)
{
    if (auto* slider = dynamic_cast<juce::Slider*>(&root))
        return slider;

    for (int index = 0; index < root.getNumChildComponents(); ++index)
        if (auto* found = findSlider(*root.getChildComponent(index)))
            return found;

    return nullptr;
}

int presetOf(const PeakGuardAudioProcessor& processor)
{
    return static_cast<int>(std::lround(processor.getApvts().getRawParameterValue(peakguard::PluginParameters::presetId)->load()));
}

float ceilingOf(const PeakGuardAudioProcessor& processor)
{
    return processor.getApvts().getRawParameterValue(peakguard::PluginParameters::ceilingId)->load();
}

} // namespace

TEST_CASE("ceiling defaults to -23 dBFS")
{
    ensureJuce();
    PeakGuardAudioProcessor processor;
    REQUIRE(ceilingOf(processor) == Catch::Approx(-23.0f));
}

TEST_CASE("ceiling persists through save and restore")
{
    ensureJuce();
    PeakGuardAudioProcessor source;
    auto* parameter = source.getApvts().getParameter(peakguard::PluginParameters::ceilingId);
    REQUIRE(parameter != nullptr);
    parameter->setValueNotifyingHost(parameter->convertTo0to1(-12.5f));
    REQUIRE(ceilingOf(source) == Catch::Approx(-12.5f).margin(0.011f));

    juce::MemoryBlock state;
    source.getStateInformation(state);
    REQUIRE(state.getSize() > 0);

    PeakGuardAudioProcessor restored;
    restored.setStateInformation(state.getData(), static_cast<int>(state.getSize()));
    REQUIRE(ceilingOf(restored) == Catch::Approx(ceilingOf(source)).margin(0.011f));
}

TEST_CASE("invalid state is ignored and out of range values are clamped")
{
    ensureJuce();
    const char junk[] = "this is not a plugin state";
    PeakGuardAudioProcessor processor;
    processor.setStateInformation(junk, static_cast<int>(sizeof(junk)));
    REQUIRE(ceilingOf(processor) == Catch::Approx(-23.0f));
    processor.setStateInformation(nullptr, 0);
    REQUIRE(ceilingOf(processor) == Catch::Approx(-23.0f));

    StateProbe probe;
    auto* parameter = probe.getApvts().getParameter(peakguard::PluginParameters::ceilingId);
    parameter->setValueNotifyingHost(parameter->convertTo0to1(-18.0f));
    juce::MemoryBlock state;
    probe.getStateInformation(state);
    auto xml = probe.readXml(state.getData(), static_cast<int>(state.getSize()));
    REQUIRE(xml != nullptr);

    auto* value = xml->getChildByName("PARAM");
    REQUIRE(value != nullptr);
    value->setAttribute("value", 25.0);

    juce::MemoryBlock invalid;
    probe.writeXml(*xml, invalid);
    PeakGuardAudioProcessor restored;
    restored.setStateInformation(invalid.getData(), static_cast<int>(invalid.getSize()));
    REQUIRE(ceilingOf(restored) == Catch::Approx(peakguard::DspDefaults::maxCeilingDb).margin(0.02f));
}

TEST_CASE("processor reports lookahead latency and accepts mono or stereo")
{
    ensureJuce();
    PeakGuardAudioProcessor processor;
    processor.prepareToPlay(48000.0, 256);
    const int expected = static_cast<int>(std::lround(48000.0 * static_cast<double>(peakguard::DspDefaults::lookaheadMs) / 1000.0))
                         + peakguard::Oversampler::latencySamples;
    REQUIRE(processor.getLatencySamples() == expected);

    juce::AudioProcessor::BusesLayout mono;
    mono.inputBuses.add(juce::AudioChannelSet::mono());
    mono.outputBuses.add(juce::AudioChannelSet::mono());
    REQUIRE(processor.isBusesLayoutSupported(mono));

    juce::AudioProcessor::BusesLayout stereo;
    stereo.inputBuses.add(juce::AudioChannelSet::stereo());
    stereo.outputBuses.add(juce::AudioChannelSet::stereo());
    REQUIRE(processor.isBusesLayoutSupported(stereo));

    juce::AudioProcessor::BusesLayout surround;
    surround.inputBuses.add(juce::AudioChannelSet::create5point1());
    surround.outputBuses.add(juce::AudioChannelSet::create5point1());
    REQUIRE_FALSE(processor.isBusesLayoutSupported(surround));
}

TEST_CASE("editor exposes the ceiling and keeps the plugin size")
{
    ensureJuce();
    PeakGuardAudioProcessor processor;
    std::unique_ptr<juce::AudioProcessorEditor> editor(processor.createEditor());
    REQUIRE(editor != nullptr);
    REQUIRE(editor->getWidth() == 400);
    REQUIRE(editor->getHeight() == 300);

    auto* slider = findSlider(*editor);
    REQUIRE(slider != nullptr);
    REQUIRE(slider->getValue() == Catch::Approx(-23.0f).margin(0.011f));

    slider->setValue(-31.25, juce::sendNotificationSync);
    REQUIRE(ceilingOf(processor) == Catch::Approx(-31.25f).margin(0.011f));

    auto* transparent = findButton(*editor, "Transparent");
    auto* fast = findButton(*editor, "Fast");
    REQUIRE(transparent != nullptr);
    REQUIRE(fast != nullptr);
    REQUIRE(transparent->getToggleState());
    REQUIRE_FALSE(fast->getToggleState());

    REQUIRE(static_cast<bool>(fast->onClick));
    fast->onClick();
    REQUIRE(presetOf(processor) == 3);
    REQUIRE(fast->getToggleState());
    REQUIRE_FALSE(transparent->getToggleState());
}

TEST_CASE("preset defaults to transparent, persists, and updates latency")
{
    ensureJuce();
    PeakGuardAudioProcessor processor;
    REQUIRE(presetOf(processor) == 0);

    processor.prepareToPlay(48000.0, 256);
    const int transparentLatency = static_cast<int>(std::lround(48000.0 * static_cast<double>(peakguard::limiterPresets[0].lookaheadMs) / 1000.0))
                                   + peakguard::Oversampler::latencySamples;
    REQUIRE(processor.getLatencySamples() == transparentLatency);

    auto* parameter = processor.getApvts().getParameter(peakguard::PluginParameters::presetId);
    REQUIRE(parameter != nullptr);
    parameter->setValueNotifyingHost(parameter->convertTo0to1(3.0f));

    juce::AudioBuffer<float> buffer(2, 64);
    buffer.clear();
    juce::MidiBuffer midi;
    processor.processBlock(buffer, midi);

    const int fastLatency = static_cast<int>(std::lround(48000.0 * static_cast<double>(peakguard::limiterPresets[3].lookaheadMs) / 1000.0))
                            + peakguard::Oversampler::latencySamples;
    REQUIRE(processor.getLatencySamples() == fastLatency);

    juce::MemoryBlock state;
    processor.getStateInformation(state);
    PeakGuardAudioProcessor restored;
    restored.setStateInformation(state.getData(), static_cast<int>(state.getSize()));
    REQUIRE(presetOf(restored) == 3);
    REQUIRE(ceilingOf(restored) == Catch::Approx(-23.0f));
}
