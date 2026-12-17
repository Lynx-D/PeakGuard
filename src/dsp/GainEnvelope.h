#pragma once

namespace peakguard
{

// One-pole smoother running on gain in decibels.
// Attack and release are separate. The output never exceeds unity.
class GainEnvelope
{
public:
    void prepare(double sampleRate);
    void setAttackMs(float attackMs);
    void setReleaseMs(float releaseMs);
    void reset();

    float process(float targetGain);
    float getCurrentGain() const noexcept { return currentGain; }

private:
    void updateCoefficients();
    float coefficientForSeconds(float seconds) const;

    double sampleRate = 48000.0;
    float attackSeconds = 0.0008f;
    float releaseSeconds = 0.2f;
    float attackCoeff = 0.0f;
    float releaseCoeff = 0.0f;
    float currentDb = 0.0f;
    float currentGain = 1.0f;
};

} // namespace peakguard
