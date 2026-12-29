#include "VocalCorrectionMixCoordinator.h"

#include <algorithm>
#include <cstdint>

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
    const CorrectionMixStage::Settings& settings)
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

        PitchRatioTimeline::Control control;
        if (timeline.query(firstOutputSample + static_cast<std::uint64_t>(i),
                           control))
            wetScratch_[i] = control.regionWet;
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
