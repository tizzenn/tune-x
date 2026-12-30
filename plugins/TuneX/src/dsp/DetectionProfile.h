#pragma once

namespace tunex
{

// These are TUNE-X starting points using its own detector controls.
// The labels mirror AIR's published UI terminology; the values do not
// represent AIR's undocumented internal detection settings.
constexpr float clampDetectionPercent(float percent) noexcept
{
    return percent < 0.0f ? 0.0f : (percent > 100.0f ? 100.0f : percent);
}

constexpr float yinThresholdForDetectionPercent(float percent) noexcept
{
    return 0.08f + 0.0017f * clampDetectionPercent(percent);
}

constexpr float minPitchConfidenceForDetectionPercent(float percent) noexcept
{
    return 0.72f - 0.0018f * clampDetectionPercent(percent);
}

constexpr float detectionPercentForProfile(int profile) noexcept
{
    switch (profile)
    {
        case 0: return 65.0f; // Unworried
        case 1: return 50.0f; // Default
        case 2: return 35.0f; // Selective
        case 3: return 20.0f; // Picky
        case 4: return 85.0f; // Blind
        default: return 50.0f;
    }
}

} // namespace tunex
