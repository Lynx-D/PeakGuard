#pragma once

namespace peakguard
{

struct LimiterPreset
{
    const char* name;
    const char* summary;
    float lookaheadMs;
    float attackMs;
    float releaseMs;
};

// The first preset is the default and matches DspDefaults::lookaheadMs, attackMs and releaseMs.
inline constexpr LimiterPreset limiterPresets[] = {
    { "Transparent", "Slow release, least pumping", 5.0f, 0.8f, 200.0f },
    { "Smooth", "Longer lookahead, very gradual", 8.0f, 1.2f, 350.0f },
    { "Voice", "Faster recovery for speech", 4.0f, 0.6f, 120.0f },
    { "Fast", "Short lookahead, quick release", 2.0f, 0.3f, 50.0f },
};

inline constexpr int limiterPresetCount = static_cast<int>(sizeof(limiterPresets) / sizeof(limiterPresets[0]));

constexpr float maximumLookaheadMs()
{
    float maximum = 0.0f;
    for (const auto& preset : limiterPresets)
        maximum = maximum < preset.lookaheadMs ? preset.lookaheadMs : maximum;
    return maximum;
}

struct DspDefaults
{
    static constexpr float ceilingDb = -23.0f;
    static constexpr float minCeilingDb = -40.0f;
    static constexpr float maxCeilingDb = 0.0f;
    static constexpr float lookaheadMs = limiterPresets[0].lookaheadMs;
    static constexpr float releaseMs = limiterPresets[0].releaseMs;
    static constexpr float attackMs = limiterPresets[0].attackMs;
    static constexpr double ceilingSmoothingSeconds = 0.02;
    // Extra attenuation applied only while the detector is over the ceiling.
    // 4x true-peak detection is not an ITU-R BS.1770 meter; this margin absorbs
    // residual filter and attack error. Signals at or below the ceiling stay at unity gain.
    static constexpr float limitingHeadroomDb = 0.20f;
    // Ignores detector error far below 0.01 dB so a signal sitting on the ceiling stays at unity gain.
    static constexpr float detectionTolerance = 1.0001f;
};

} // namespace peakguard
