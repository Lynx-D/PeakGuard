#pragma once

#include <cstdint>
#include <vector>

namespace peakguard
{

// Sliding-window maximum. Allocates only in prepare().
class PeakDetector
{
public:
    void prepare(int windowSamples);
    // Shrinks or grows the active window inside the buffer allocated by prepare(). No allocation.
    void setWindowSamples(int windowSamples);
    void reset();
    float push(float value);

private:
    std::vector<float> values;
    std::vector<std::int64_t> indices;
    int windowSamples = 1;
    int head = 0;
    int tail = 0;
    int count = 0;
    std::int64_t position = 0;
};

} // namespace peakguard
