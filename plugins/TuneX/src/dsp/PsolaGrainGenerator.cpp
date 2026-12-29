#include "PsolaGrainGenerator.h"

#include "PsolaAudioHistory.h"

#include <algorithm>
#include <cmath>

namespace tunex
{
namespace
{
constexpr float kPi = 3.14159265358979323846f;
constexpr float kMinPitchRatio = 0.25f;
constexpr float kMaxPitchRatio = 4.0f;
}

PsolaGrainGenerator::Result PsolaGrainGenerator::generate(
    const PsolaAudioHistory& history,
    std::uint64_t sourceCenter,
    float sourcePeriodSamples,
    float pitchRatio,
    float* weightedSamples,
    float* windowWeights,
    int capacity) const
{
    Result result;
    if (!history.isConfigured() || !history.hasSamples() ||
        !weightedSamples || !windowWeights || capacity < 1 ||
        !std::isfinite(sourcePeriodSamples) ||
        !std::isfinite(pitchRatio) || sourcePeriodSamples < 4.0f ||
        pitchRatio < kMinPitchRatio || pitchRatio > kMaxPitchRatio)
        return result;

    const float synthesisPeriod = sourcePeriodSamples / pitchRatio;
    if (!std::isfinite(synthesisPeriod) || synthesisPeriod < 2.0f ||
        synthesisPeriod > static_cast<float>((capacity - 1) / 2))
        return result;

    const int halfWidth = static_cast<int>(std::ceil(synthesisPeriod));
    const int sampleCount = 2 * halfWidth + 1;
    if (sampleCount > capacity)
        return result;

    const double sourceRadius =
        static_cast<double>(halfWidth) * static_cast<double>(pitchRatio);
    const double firstSource = static_cast<double>(sourceCenter) - sourceRadius;
    const double lastSource = static_cast<double>(sourceCenter) + sourceRadius;

    if (firstSource < static_cast<double>(history.oldestSample()) ||
        lastSource > static_cast<double>(history.nextSample() - 1))
        return result;

    for (int i = 0; i < sampleCount; ++i)
    {
        const int offset = i - halfWidth;
        const double sourcePosition = static_cast<double>(sourceCenter) +
            static_cast<double>(offset) * static_cast<double>(pitchRatio);
        float sample = 0.0f;
        const float antiAliasCutoff = pitchRatio > 1.0f
            ? 1.0f / pitchRatio : 1.0f;
        if (!history.sampleBandlimited(sourcePosition, antiAliasCutoff, sample))
            return Result{};

        const float normalizedOffset =
            static_cast<float>(offset) / synthesisPeriod;
        float window = 0.5f *
            (1.0f + std::cos(kPi * normalizedOffset));
        if (window < 0.0f)
            window = 0.0f;

        weightedSamples[i] = sample * window;
        windowWeights[i] = window;
    }

    result.valid = true;
    result.sampleCount = sampleCount;
    result.halfWidth = halfWidth;
    result.sourcePeriodSamples = sourcePeriodSamples;
    result.synthesisPeriodSamples = synthesisPeriod;
    return result;
}

} // namespace tunex
