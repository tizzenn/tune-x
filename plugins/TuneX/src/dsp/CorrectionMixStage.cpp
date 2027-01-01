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

float outputGainFor(const CorrectionMixStage::Settings& settings)
{
    return std::isfinite(settings.outputGain)
        ? std::max(0.0f, std::min(4.0f, settings.outputGain)) : 1.0f;
}

float smoothingCoefficient(float sampleRate, float smoothingMs)
{
    const float duration = std::isfinite(smoothingMs)
        ? std::max(0.0f, smoothingMs) : 0.0f;
    return duration <= 0.0f
        ? 1.0f
        : 1.0f - std::exp(-1000.0f / (sampleRate * duration));
}
}

void CorrectionMixStage::process(const float* dry, const float* corrected,
                                 float* output, int sampleCount,
                                 float sampleRate, float regionWet,
                                 const Settings& settings)
{
    if (output == nullptr || sampleCount <= 0)
        return;

    if (dry == nullptr || corrected == nullptr ||
        !std::isfinite(sampleRate) || sampleRate <= 0.0f)
    {
        if (dry != nullptr)
            for (int i = 0; i < sampleCount; ++i) output[i] = dry[i];
        else
            for (int i = 0; i < sampleCount; ++i) output[i] = 0.0f;
        return;
    }

    const float mix = settings.bypass
        ? 0.0f : clamp01(settings.userMix) * clamp01(regionWet);
    const float gain = outputGainFor(settings);
    const float coefficient = smoothingCoefficient(sampleRate,
                                                     settings.smoothingMs);

    for (int i = 0; i < sampleCount; ++i)
    {
        wetAmount_ += coefficient * (mix - wetAmount_);
        const float dryAmount = 1.0f - wetAmount_;
        output[i] = gain * (dryAmount * dry[i] +
                            wetAmount_ * corrected[i]);
    }
    wetAmount_ = clamp01(wetAmount_);
}

void CorrectionMixStage::processWithWetEnvelope(
    const float* dry,
    const float* corrected,
    float* output,
    int sampleCount,
    float sampleRate,
    const float* regionWet,
    const Settings& settings)
{
    if (output == nullptr || sampleCount <= 0)
        return;

    if (dry == nullptr || corrected == nullptr || regionWet == nullptr ||
        !std::isfinite(sampleRate) || sampleRate <= 0.0f)
    {
        if (dry != nullptr)
            for (int i = 0; i < sampleCount; ++i) output[i] = dry[i];
        else
            for (int i = 0; i < sampleCount; ++i) output[i] = 0.0f;
        return;
    }

    const float userMix = settings.bypass ? 0.0f : clamp01(settings.userMix);
    const float gain = outputGainFor(settings);
    const float coefficient = smoothingCoefficient(sampleRate,
                                                     settings.smoothingMs);

    for (int i = 0; i < sampleCount; ++i)
    {
        const float target = userMix * clamp01(regionWet[i]);
        wetAmount_ += coefficient * (target - wetAmount_);
        const float dryAmount = 1.0f - wetAmount_;
        output[i] = gain * (dryAmount * dry[i] +
                            wetAmount_ * corrected[i]);
    }
    wetAmount_ = clamp01(wetAmount_);
}

void CorrectionMixStage::reset(float wetAmount)
{
    wetAmount_ = clamp01(wetAmount);
}

} // namespace tunex
