#include "dsp/GainEnvelope.h"

#include <algorithm>
#include <cmath>

namespace peakguard
{

void GainEnvelope::prepare(double newSampleRate)
{
    sampleRate = std::max(1.0, newSampleRate);
    updateCoefficients();
    reset();
}

void GainEnvelope::setAttackMs(float attackMs)
{
    attackSeconds = std::max(0.0f, attackMs) * 0.001f;
    updateCoefficients();
}

void GainEnvelope::setReleaseMs(float releaseMs)
{
    releaseSeconds = std::max(0.0f, releaseMs) * 0.001f;
    updateCoefficients();
}

void GainEnvelope::reset()
{
    currentDb = 0.0f;
    currentGain = 1.0f;
}

void GainEnvelope::updateCoefficients()
{
    attackCoeff = coefficientForSeconds(attackSeconds);
    releaseCoeff = coefficientForSeconds(releaseSeconds);
}

float GainEnvelope::coefficientForSeconds(float seconds) const
{
    if (seconds <= 0.0f)
        return 0.0f;
    return std::exp(-1.0f / (seconds * static_cast<float>(sampleRate)));
}

float GainEnvelope::process(float targetGain)
{
    const float target = std::clamp(targetGain, 0.0f, 1.0f);

    // Stay at exactly 1 while the detector does not ask for reduction.
    if (target >= 1.0f && currentDb >= -1.0e-5f)
    {
        currentDb = 0.0f;
        currentGain = 1.0f;
        return 1.0f;
    }

    const float targetDb = 20.0f * std::log10(std::max(target, 1.0e-8f));
    const float coefficient = targetDb < currentDb ? attackCoeff : releaseCoeff;
    currentDb = targetDb + coefficient * (currentDb - targetDb);

    if (target >= 1.0f && currentDb > -0.001f)
        currentDb = 0.0f;

    currentGain = std::pow(10.0f, currentDb * 0.05f);
    if (currentGain > 1.0f)
    {
        currentGain = 1.0f;
        currentDb = 0.0f;
    }

    return currentGain;
}

} // namespace peakguard
