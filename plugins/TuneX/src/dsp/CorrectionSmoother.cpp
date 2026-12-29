#include "CorrectionSmoother.h"

#include <cmath>

namespace tunex
{

float CorrectionSmoother::process(float targetCents,
                                  float frameDurationMs,
                                  float timeMs)
{
    if (!std::isfinite(targetCents) || !std::isfinite(frameDurationMs) ||
        !std::isfinite(timeMs) || frameDurationMs <= 0.0f || timeMs < 0.0f)
        return currentCents_;

    if (!initialized_)
    {
        currentCents_ = 0.0f;
        initialized_ = true;
    }

    if (timeMs <= 0.0f)
    {
        currentCents_ = targetCents;
        return currentCents_;
    }

    const float alpha = 1.0f - std::exp(-frameDurationMs / timeMs);
    currentCents_ += alpha * (targetCents - currentCents_);
    return currentCents_;
}

void CorrectionSmoother::reset(float initialCents)
{
    currentCents_ = std::isfinite(initialCents) ? initialCents : 0.0f;
    initialized_ = true;
}

} // namespace tunex
