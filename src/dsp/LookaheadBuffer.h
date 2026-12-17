#pragma once

#include <vector>

namespace peakguard
{

// Integer delay. A delay of N returns the sample written N pushes earlier.
class LookaheadBuffer
{
public:
    void prepare(int numChannels, int maxDelaySamples);
    void setDelaySamples(int delaySamples);
    void reset();
    int getDelaySamples() const noexcept { return delaySamples; }

    void pushFrame(const float* input, float* delayed, int numChannels);

private:
    std::vector<std::vector<float>> buffer;
    int numChannels = 0;
    int capacity = 1;
    int delaySamples = 0;
    int writePosition = 0;
};

} // namespace peakguard
