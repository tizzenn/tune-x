#include "PsolaGrainGenerator.h"

#include "PsolaAudioHistory.h"

#include <algorithm>
#include <cmath>
#include <limits>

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
    if (!std::isfinite(synthesisPeriod) || synthesisPeriod < 2.0f)
        return result;

    // Keep source grains at their original sample rate. Resampling each
    // grain by pitchRatio shifts the spectral envelope/formants along with
    // the fundamental. Pitch is changed by the spacing of synthesis marks,
    // not by time-scaling the waveform inside a grain.
    // A grain must contain at least one full source cycle, while also
    // spanning enough output time to overlap its neighbours when shifting
    // down. This bounds the window without resampling the source waveform.
    const float grainHalfWidth = std::max(
        0.5f * sourcePeriodSamples, synthesisPeriod);
    if (grainHalfWidth > static_cast<float>((capacity - 1) / 2))
        return result;
    const int halfWidth = static_cast<int>(std::ceil(grainHalfWidth));
    const int sampleCount = 2 * halfWidth + 1;
    if (sampleCount > capacity)
        return result;

    const std::uint64_t sourceRadius =
        static_cast<std::uint64_t>(halfWidth);
    if (sourceCenter < sourceRadius ||
        sourceCenter > std::numeric_limits<std::uint64_t>::max() - sourceRadius)
        return result;
    const std::uint64_t firstSource = sourceCenter - sourceRadius;
    const std::uint64_t lastSource = sourceCenter + sourceRadius;

    if (firstSource < history.oldestSample() ||
        lastSource >= history.nextSample())
        return result;

    for (int i = 0; i < sampleCount; ++i)
    {
        const int offset = i - halfWidth;
        float sample = 0.0f;
        if (offset < 0)
        {
            const std::uint64_t distance = static_cast<std::uint64_t>(-offset);
            if (sourceCenter < distance ||
                !history.sampleAt(sourceCenter - distance, sample))
                return Result{};
        }
        else if (!history.sampleAt(sourceCenter +
                                   static_cast<std::uint64_t>(offset), sample))
        {
            return Result{};
        }

        const float normalizedOffset =
            static_cast<float>(offset) / static_cast<float>(halfWidth);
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
