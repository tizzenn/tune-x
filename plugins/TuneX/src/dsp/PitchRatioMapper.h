#pragma once

namespace tunex
{

// Converts a smoothed pitch correction in cents into a bounded PSOLA ratio.
// Positive cents raise pitch; negative cents lower it.
class PitchRatioMapper
{
public:
    static constexpr float MinRatio = 0.25f;
    static constexpr float MaxRatio = 4.0f;

    struct Result
    {
        float ratio = 1.0f;
        bool valid = false;
        bool clamped = false;
    };

    Result fromCorrectionCents(float correctionCents) const;
};

} // namespace tunex
