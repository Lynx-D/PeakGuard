#include "dsp/Oversampler.h"

#include <algorithm>
#include <cmath>
#include <cstddef>

namespace peakguard
{

void Oversampler::buildCoefficients()
{
    if (coefficientsReady)
        return;

    constexpr int tapCount = filterTaps;
    constexpr int mid = (tapCount - 1) / 2;
    constexpr double beta = 8.6;
    constexpr double pi = 3.14159265358979323846;
    const double bessel0 = std::cyl_bessel_i(0.0, beta);

    double prototype[tapCount];
    for (int n = 0; n < tapCount; ++n)
    {
        const double t = (2.0 * n) / (tapCount - 1) - 1.0;
        const double window = std::cyl_bessel_i(0.0, beta * std::sqrt(std::max(0.0, 1.0 - t * t))) / bessel0;
        const double x = (n - mid) / static_cast<double>(factor);
        const double sinc = (std::abs(x) < 1.0e-12) ? 1.0 : std::sin(pi * x) / (pi * x);
        prototype[n] = sinc * window;
    }

    for (int phase = 0; phase < factor; ++phase)
    {
        int count = 0;
        for (int k = 0; factor * k + phase < tapCount; ++k)
            ++count;

        phaseTapCount[phase] = count;
        double sum = 0.0;
        for (int k = 0; k < count; ++k)
        {
            phaseCoeffs[phase][k] = static_cast<float>(prototype[factor * k + phase]);
            sum += prototype[factor * k + phase];
        }

        const float normaliser = static_cast<float>(std::abs(sum) < 1.0e-12 ? 1.0 : 1.0 / sum);
        for (int k = 0; k < count; ++k)
            phaseCoeffs[phase][k] *= normaliser;
    }

    coefficientsReady = true;
}

void Oversampler::prepare(int numChannels)
{
    buildCoefficients();
    preparedChannels = std::clamp(numChannels, 1, 2);
    historySize = 0;
    for (int phase = 0; phase < factor; ++phase)
        historySize = std::max(historySize, phaseTapCount[phase]);

    reset();
}

void Oversampler::reset()
{
    historyPosition = 0;
    for (auto& channel : history)
        std::fill(std::begin(channel), std::end(channel), 0.0f);
}

void Oversampler::processFrame(const float* channelSamples, int numChannels, float* upsampledAbs)
{
    const int channels = std::min(preparedChannels, std::max(0, numChannels));
    if (channels == 0 || historySize <= 0)
    {
        for (int phase = 0; phase < factor; ++phase)
            upsampledAbs[phase] = 0.0f;
        return;
    }

    for (int channel = 0; channel < channels; ++channel)
    {
        const float sample = channelSamples[channel];
        history[channel][historyPosition] = std::isfinite(sample) ? sample : 0.0f;
    }

    for (int phase = 0; phase < factor; ++phase)
    {
        float peak = 0.0f;
        const int taps = phaseTapCount[phase];
        for (int channel = 0; channel < channels; ++channel)
        {
            float value = 0.0f;
            for (int k = 0; k < taps; ++k)
            {
                int index = historyPosition - k;
                if (index < 0)
                    index += historySize;
                value += phaseCoeffs[phase][k] * history[channel][index];
            }
            peak = std::max(peak, std::abs(value));
        }
        upsampledAbs[phase] = peak;
    }

    historyPosition = (historyPosition + 1) % historySize;
}

} // namespace peakguard
