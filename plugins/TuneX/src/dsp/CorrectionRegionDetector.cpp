#include "CorrectionRegionDetector.h"

#include <algorithm>
#include <cmath>

namespace tunex
{
namespace
{
float clamp01(float value)
{
    if (!std::isfinite(value)) return 0.0f;
    return std::max(0.0f, std::min(1.0f, value));
}

float onePole(float current, float target, float durationMs, float timeMs)
{
    if (timeMs <= 0.0f || durationMs <= 0.0f) return target;
    const float coefficient = 1.0f - std::exp(-timeMs / durationMs);
    return current + coefficient * (target - current);
}
}

float CorrectionRegionDetector::process(const Analysis& analysis,
                                         float frameDurationMs,
                                         const Settings& settings)
{
    if (!std::isfinite(frameDurationMs) || frameDurationMs <= 0.0f)
        return wetAmount_;

    const float confidence = clamp01(analysis.pitchConfidence);
    const float highFrequency = clamp01(analysis.highFrequencyRatio);
    const float transient = clamp01(analysis.transientStrength);
    const float minConfidence = clamp01(settings.minPitchConfidence);

    float targetWet = 0.0f;
    if (analysis.voiced && confidence >= minConfidence)
    {
        const float hfStart = clamp01(settings.highFrequencyStart);
        const float transientStart = clamp01(settings.transientStart);
        const float hfProtection = highFrequency <= hfStart ? 1.0f
            : 1.0f - clamp01((highFrequency - hfStart) / std::max(0.001f, 1.0f - hfStart));
        const float transientProtection = transient <= transientStart ? 1.0f
            : 1.0f - clamp01((transient - transientStart) / std::max(0.001f, 1.0f - transientStart));
        const float confidenceRamp = clamp01((confidence - minConfidence) /
                                             std::max(0.001f, 1.0f - minConfidence));
        targetWet = confidenceRamp * hfProtection * transientProtection;
    }

    // Return to dry quickly around consonants; re-enter correction gently.
    const float timeConstant = targetWet < wetAmount_
        ? std::max(0.0f, settings.dryReleaseMs)
        : std::max(0.0f, settings.wetAttackMs);
    wetAmount_ = clamp01(onePole(wetAmount_, targetWet, timeConstant, frameDurationMs));
    return wetAmount_;
}

} // namespace tunex
