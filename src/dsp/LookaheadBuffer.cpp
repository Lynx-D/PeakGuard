#include "dsp/LookaheadBuffer.h"

#include <algorithm>

namespace peakguard
{

void LookaheadBuffer::prepare(int channels, int maxDelaySamples)
{
    numChannels = std::max(1, channels);
    capacity = std::max(1, maxDelaySamples + 1);
    buffer.assign(static_cast<std::size_t>(numChannels), std::vector<float>(static_cast<std::size_t>(capacity), 0.0f));
    delaySamples = 0;
    writePosition = 0;
}

void LookaheadBuffer::setDelaySamples(int delay)
{
    delaySamples = std::clamp(delay, 0, std::max(0, capacity - 1));
}

void LookaheadBuffer::reset()
{
    writePosition = 0;
    for (auto& channel : buffer)
        std::fill(channel.begin(), channel.end(), 0.0f);
}

void LookaheadBuffer::pushFrame(const float* input, float* delayed, int channels)
{
    const int count = std::min(channels, numChannels);
    if (count <= 0 || capacity <= 0)
        return;

    if (delaySamples == 0)
    {
        for (int channel = 0; channel < count; ++channel)
        {
            delayed[channel] = input[channel];
            buffer[static_cast<std::size_t>(channel)][static_cast<std::size_t>(writePosition)] = input[channel];
        }
        writePosition = (writePosition + 1) % capacity;
        return;
    }

    int readPosition = writePosition - delaySamples;
    if (readPosition < 0)
        readPosition += capacity;

    for (int channel = 0; channel < count; ++channel)
    {
        auto& line = buffer[static_cast<std::size_t>(channel)];
        delayed[channel] = line[static_cast<std::size_t>(readPosition)];
        line[static_cast<std::size_t>(writePosition)] = input[channel];
    }

    writePosition = (writePosition + 1) % capacity;
}

} // namespace peakguard
