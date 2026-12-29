#include "CorrectionMixStage.h"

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
}

void CorrectionMixStage::process(const float* dry, const float* corrected, float* output,
                                 int sampleCount, float sampleRate, float regionWet,
                                 const Settings& settings)
{
    if (output == nullptr || sampleCount <= 0)
        return;

    if (dry == nullptr || corrected == nullptr || !std::isfinite(sampleRate) || sampleRate <= 0.0f)
    {
        if (dry != nullptr)
            for (int i = 0; i < sampleCount; ++i) output[i] = dry[i];
        else
            for (int i = 0; i < sampleCount; ++i) output[i] = 0.0f;
        return;
    }

    const float mix = settings.bypass ? 0.0f : clamp01(settings.userMix) * clamp01(regionWet);
    const float gain = std::isfinite(settings.outputGain)
        ? std::max(0.0f, std::min(4.0f, settings.outputGain)) : 1.0f;
    const float smoothingMs = std::max(0.0f, settings.smoothingMs);
    const float coefficient = smoothingMs <= 0.0f
        ? 1.0f
        : 1.0f - std::exp(-1000.0f / (sampleRate * smoothingMs));

    for (int i = 0; i < sampleCount; ++i)
    {
        wetAmount_ += coefficient * (mix - wetAmount_);
        output[i] = gain * (dry[i] + wetAmount_ * (corrected[i] - dry[i]));
    }
    wetAmount_ = clamp01(wetAmount_);
}

void CorrectionMixStage::reset(float wetAmount)
{
    wetAmount_ = clamp01(wetAmount);
}

} // namespace tunex
