#include "dsp/PeakDetector.h"

#include <algorithm>

namespace peakguard
{

void PeakDetector::prepare(int window)
{
    windowSamples = std::max(1, window);
    values.assign(static_cast<std::size_t>(windowSamples), 0.0f);
    indices.assign(static_cast<std::size_t>(windowSamples), 0);
    reset();
}

void PeakDetector::setWindowSamples(int window)
{
    if (values.empty())
        return;

    window = std::clamp(window, 1, static_cast<int>(values.size()));
    if (window == windowSamples)
        return;

    windowSamples = window;
    reset();
}

void PeakDetector::reset()
{
    std::fill(values.begin(), values.end(), 0.0f);
    head = 0;
    tail = 0;
    count = 0;
    position = 0;
}

float PeakDetector::push(float value)
{
    if (windowSamples <= 0)
        return value;

    const int window = windowSamples;
    while (count > 0 && indices[static_cast<std::size_t>(head)] <= position - window)
    {
        head = (head + 1) % window;
        --count;
    }

    while (count > 0)
    {
        const int backSlot = (tail - 1 + window) % window;
        const auto backPosition = indices[static_cast<std::size_t>(backSlot)];
        const float backValue = values[static_cast<std::size_t>(backPosition % window)];
        if (backValue <= value)
        {
            tail = backSlot;
            --count;
        }
        else
        {
            break;
        }
    }

    indices[static_cast<std::size_t>(tail)] = position;
    tail = (tail + 1) % window;
    ++count;
    values[static_cast<std::size_t>(position % window)] = value;

    const auto maxPosition = indices[static_cast<std::size_t>(head)];
    const float maximum = values[static_cast<std::size_t>(maxPosition % window)];
    ++position;
    return maximum;
}

} // namespace peakguard
