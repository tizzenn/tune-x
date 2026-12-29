#include "PitchCorrectionEngine.h"

#include <algorithm>
#include <cmath>

namespace tunex
{
namespace
{
float clampPercent(float value)
{
    return std::max(0.0f, std::min(100.0f, value));
}

float interpolateLog(float slowMs, float fastMs, float speedPercent)
{
    const float t = clampPercent(speedPercent) / 100.0f;
    return slowMs * std::pow(fastMs / slowMs, t);
}
}

float PitchCorrectionEngine::timeConstantForSpeed(float speedPercent,
                                                   CorrectionMode mode)
{
    switch (mode)
    {
        case CorrectionMode::Musical:
            return interpolateLog(220.0f, 8.0f, speedPercent);
        case CorrectionMode::Melodic:
            return interpolateLog(120.0f, 2.0f, speedPercent);
        case CorrectionMode::HardTune:
            return interpolateLog(45.0f, 0.5f, speedPercent);
    }
    return interpolateLog(220.0f, 8.0f, speedPercent);
}

PitchCorrectionEngine::Result PitchCorrectionEngine::process(
    float inputFrequencyHz,
    int keyRoot,
    ScaleType scale,
    float strengthPercent,
    float speedPercent,
    CorrectionMode mode,
    float frameDurationMs,
    float referenceHz,
    float fineTuneCents,
    unsigned short customMask)
{
    Result result;
    if (!std::isfinite(strengthPercent) || !std::isfinite(speedPercent) ||
        !std::isfinite(frameDurationMs) || frameDurationMs <= 0.0f)
        return result;

    const auto quantized = quantizer_.quantize(inputFrequencyHz, keyRoot, scale,
                                                referenceHz, fineTuneCents, customMask);
    if (!quantized.valid)
        return result;

    const float strength = clampPercent(strengthPercent) / 100.0f;
    const float desiredCorrection = quantized.centsToTarget * strength;
    const float timeMs = timeConstantForSpeed(speedPercent, mode);

    result.targetFrequencyHz = quantized.targetFrequencyHz;
    result.unsmoothedCorrectionCents = desiredCorrection;
    result.timeConstantMs = timeMs;
    result.correctionCents = smoother_.process(desiredCorrection,
                                                frameDurationMs, timeMs);
    result.valid = true;
    return result;
}

void PitchCorrectionEngine::reset()
{
    smoother_.reset();
}

} // namespace tunex
