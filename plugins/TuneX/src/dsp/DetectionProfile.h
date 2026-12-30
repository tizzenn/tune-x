#pragma once

namespace tunex
{

// These are TUNE-X starting points using its own detector controls.
// The labels mirror AIR's published UI terminology; the values do not
// represent AIR's undocumented internal detection settings.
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
