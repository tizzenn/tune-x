#include "VocalCorrectionMixCoordinator.h"

#include <algorithm>
#include <cstdint>\n#include <cmath>

namespace tunex
{

bool VocalCorrectionMixCoordinator::configure(float* wetScratch, int capacity)
{
    if (!wetScratch || capacity < 1)
        return false;
    wetScratch_ = wetScratch;
    capacity_ = capacity;
    mixStage_.reset();
    return true;
}

bool VocalCorrectionMixCoordinator::process(
    const PitchRatioTimeline& timeline,
    std::uint64_t firstOutputSample,
    const float* dry,
    const float* corrected,
    float* output,
    int sampleCount,
    float sampleRate,
    const CorrectionMixStage::Settings& settings,
    std::uint64_t controlLatencySamples)
{
    if (!wetScratch_ || capacity_ < 1 || !dry || !corrected ||
        !output || sampleCount < 1 || sampleCount > capacity_)
        return false;

    bool completeCoverage = true;
    for (int i = 0; i < sampleCount; ++i)
    {
        if (static_cast<std::uint64_t>(i) >
            UINT64_MAX - firstOutputSample)
            return false;

        const std::uint64_t outputSample =
            firstOutputSample + static_cast<std::uint64_t>(i);
        if (outputSample < controlLatencySamples)
        {
            // The delayed dry path has not yet reached its first source
            // sample; this leading output region is intentionally dry.
            wetScratch_[i] = 0.0f;
            continue;
        }

        PitchRatioTimeline::Control control;
        const std::uint64_t sourceSample =
            outputSample - controlLatencySamples;
        if (timeline.query(sourceSample, control))
        {
            // At unity pitch ratio PSOLA must not rewrite an already-correct
            // waveform. Treat sub-half-cent corrections as transparent and
            // let the latency-aligned dry path pass unchanged.
            constexpr float kUnityToleranceCents = 0.5f;
            const float correctionCents =
                1200.0f * std::log2(control.pitchRatio);
            wetScratch_[i] =
                std::fabs(correctionCents) <= kUnityToleranceCents
                    ? 0.0f : control.regionWet;
        }
        else
        {
            wetScratch_[i] = 0.0f;
            completeCoverage = false;
        }
    }

    mixStage_.processWithWetEnvelope(
        dry, corrected, output, sampleCount, sampleRate,
        wetScratch_, settings);
    return completeCoverage;
}

void VocalCorrectionMixCoordinator::reset(float wetAmount)
{
    mixStage_.reset(wetAmount);
}

} // namespace tunex
