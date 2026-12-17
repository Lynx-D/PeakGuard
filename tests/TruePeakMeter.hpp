#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <vector>

// Independent 16x Hann-window interpolator. Deliberately not the plugin's 4x Kaiser detector.
inline float measureTruePeak(const std::vector<float>& signal)
{
    constexpr int factor = 16;
    constexpr int taps = factor * 24 + 1;
    constexpr int mid = (taps - 1) / 2;
    constexpr double pi = 3.14159265358979323846;

    std::vector<double> prototype(static_cast<std::size_t>(taps));
    for (int n = 0; n < taps; ++n)
    {
        const double window = 0.5 * (1.0 - std::cos(2.0 * pi * n / (taps - 1)));
        const double x = (n - mid) / static_cast<double>(factor);
        const double sinc = std::abs(x) < 1.0e-12 ? 1.0 : std::sin(pi * x) / (pi * x);
        prototype[static_cast<std::size_t>(n)] = sinc * window;
    }

    std::vector<std::vector<float>> phases(static_cast<std::size_t>(factor));
    int historySize = 1;
    for (int phase = 0; phase < factor; ++phase)
    {
        double sum = 0.0;
        for (int k = 0; factor * k + phase < taps; ++k)
        {
            const double coefficient = prototype[static_cast<std::size_t>(factor * k + phase)];
            phases[static_cast<std::size_t>(phase)].push_back(static_cast<float>(coefficient));
            sum += coefficient;
        }

        const float normaliser = static_cast<float>(std::abs(sum) < 1.0e-12 ? 1.0 : 1.0 / sum);
        for (float& coefficient : phases[static_cast<std::size_t>(phase)])
            coefficient *= normaliser;

        historySize = std::max(historySize, static_cast<int>(phases[static_cast<std::size_t>(phase)].size()));
    }

    std::vector<float> history(static_cast<std::size_t>(historySize), 0.0f);
    int position = 0;
    float peak = 0.0f;
    const int total = static_cast<int>(signal.size()) + historySize + 4;

    for (int index = 0; index < total; ++index)
    {
        const float sample = index < static_cast<int>(signal.size()) ? signal[static_cast<std::size_t>(index)] : 0.0f;
        history[static_cast<std::size_t>(position)] = sample;

        for (int phase = 0; phase < factor; ++phase)
        {
            const auto& coefficients = phases[static_cast<std::size_t>(phase)];
            float value = 0.0f;
            for (int k = 0; k < static_cast<int>(coefficients.size()); ++k)
            {
                int historyIndex = position - k;
                if (historyIndex < 0)
                    historyIndex += historySize;
                value += coefficients[static_cast<std::size_t>(k)] * history[static_cast<std::size_t>(historyIndex)];
            }
            peak = std::max(peak, std::abs(value));
        }

        position = (position + 1) % historySize;
    }

    return peak;
}
