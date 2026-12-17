#pragma once

namespace peakguard
{

// 4x linear-phase polyphase interpolator used only for true-peak detection.
// The audio path does not pass through this filter, so a unity gain leaves samples unchanged.
class Oversampler
{
public:
    static constexpr int factor = 4;
    static constexpr int filterTaps = 129;
    static constexpr int latencySamples = (filterTaps - 1) / (2 * factor);

    void prepare(int numChannels);
    void reset();

    int getLatencyInSamples() const noexcept { return latencySamples; }

    // One input frame in, `factor` absolute interpolated magnitudes out (max across channels).
    void processFrame(const float* channelSamples, int numChannels, float* upsampledAbs);

private:
    void buildCoefficients();

    float phaseCoeffs[factor][filterTaps] {};
    int phaseTapCount[factor] {};
    float history[2][filterTaps] {};
    int historySize = 0;
    int historyPosition = 0;
    int preparedChannels = 0;
    bool coefficientsReady = false;
};

} // namespace peakguard
