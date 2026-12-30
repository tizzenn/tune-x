#pragma once

namespace tunex
{

struct VocalRange
{
    float minFrequencyHz;
    float maxFrequencyHz;
};

// Provisional TUNE-X analysis windows for the five MPC-facing range choices.
// They are not claims about AIR's internal detector limits.
constexpr VocalRange vocalRangeForIndex(int index) noexcept
{
    switch (index)
    {
        case 0: return {60.0f, 180.0f};   // Very Low
        case 1: return {60.0f, 300.0f};   // Low
        case 2: return {80.0f, 500.0f};   // Mid
        case 3: return {120.0f, 800.0f};  // Mid High
        case 4: return {180.0f, 1200.0f}; // Very High
        default: return {80.0f, 500.0f}; // Mid fallback
    }
}

} // namespace tunex
