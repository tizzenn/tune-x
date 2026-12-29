#include "CorrectionFeatureExtractor.h"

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

CorrectionFeatureExtractor::Features CorrectionFeatureExtractor::processHop(
    const float* samples, int sampleCount, float sampleRate, const Settings& settings)
{
    Features result;
    if (samples == nullptr || sampleCount <= 0 || !std::isfinite(sampleRate) || sampleRate <= 0.0f)
        return result;

    const float cutoff = std::max(20.0f, std::min(settings.highPassCutoffHz, sampleRate * 0.45f));
    const float alpha = 1.0f - std::exp(-2.0f * 3.14159265358979323846f * cutoff / sampleRate);
    double totalEnergy = 0.0;
    double highEnergy = 0.0;

    for (int i = 0; i < sampleCount; ++i)
    {
        const float input = std::isfinite(samples[i]) ? samples[i] : 0.0f;
        lowPassState_ += alpha * (input - lowPassState_);
        const float high = input - lowPassState_;
        totalEnergy += static_cast<double>(input) * input;
        highEnergy += static_cast<double>(high) * high;
    }

    result.rms = static_cast<float>(std::sqrt(totalEnergy / sampleCount));
    result.highFrequencyRatio = totalEnergy > 1.0e-12
        ? clamp01(static_cast<float>(highEnergy / totalEnergy)) : 0.0f;

    const float previousEnvelope = rmsEnvelope_;
    const float hopMs = 1000.0f * sampleCount / sampleRate;
    const float envelopeMs = std::max(1.0f, settings.envelopeTimeMs);
    const float envelopeCoefficient = 1.0f - std::exp(-hopMs / envelopeMs);
    if (!initialized_)
    {
        rmsEnvelope_ = result.rms;
        initialized_ = true;
        result.transientStrength = result.rms > 0.01f ? 1.0f : 0.0f;
    }
    else
    {
        const float reference = std::max(previousEnvelope, 0.005f);
        const float riseRatio = result.rms / reference;
        const float threshold = std::max(1.0f, settings.transientThreshold);
        const float range = std::max(0.01f, settings.transientRange);
        result.transientStrength = clamp01((riseRatio - threshold) / range);
        rmsEnvelope_ += envelopeCoefficient * (result.rms - rmsEnvelope_);
    }

    return result;
}

CorrectionFeatureExtractor::Features CorrectionFeatureExtractor::processHopAt(
    const float* samples, int sampleCount, float sampleRate, const Settings& settings,
    std::uint64_t firstSampleIndex)
{
    Features result = processHop(samples, sampleCount, sampleRate, settings);
    if (samples != nullptr && sampleCount > 0 && std::isfinite(sampleRate) && sampleRate > 0.0f)
    {
        result.startSample = firstSampleIndex;
        result.endSample = firstSampleIndex + static_cast<std::uint64_t>(sampleCount - 1);
        result.centerSample = firstSampleIndex + static_cast<std::uint64_t>((sampleCount - 1) / 2);
        result.timingValid = true;
    }
    return result;
}

void CorrectionFeatureExtractor::reset()
{
    lowPassState_ = 0.0f;
    rmsEnvelope_ = 0.0f;
    initialized_ = false;
}

} // namespace tunex
