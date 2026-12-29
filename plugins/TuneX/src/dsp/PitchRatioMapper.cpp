#include "PitchRatioMapper.h"

#include <cmath>

namespace tunex
{

PitchRatioMapper::Result PitchRatioMapper::fromCorrectionCents(
    float correctionCents) const
{
    Result result;
    if (!std::isfinite(correctionCents))
        return result;

    const float rawRatio = std::exp2(correctionCents / 1200.0f);
    if (!std::isfinite(rawRatio) || rawRatio <= 0.0f)
        return result;

    result.ratio = rawRatio;
    if (result.ratio < MinRatio)
    {
        result.ratio = MinRatio;
        result.clamped = true;
    }
    else if (result.ratio > MaxRatio)
    {
        result.ratio = MaxRatio;
        result.clamped = true;
    }
    result.valid = true;
    return result;
}

} // namespace tunex
