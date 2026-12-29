#include "LatencyAlignedVocalMixStage.h"

namespace tunex
{

bool LatencyAlignedVocalMixStage::configure(
    float* dryDelayStorage,
    int dryDelayCapacity,
    int wetLatencySamples,
    float* dryScratch,
    float* wetScratch,
    int maxBlockSize)
{
    if (!dryScratch || !wetScratch || maxBlockSize < 1 ||
        !dryDelay_.configure(dryDelayStorage, dryDelayCapacity,
                             wetLatencySamples) ||
        !mixCoordinator_.configure(wetScratch, maxBlockSize))
        return false;

    dryScratch_ = dryScratch;
    wetScratch_ = wetScratch;
    maxBlockSize_ = maxBlockSize;
    reset();
    return true;
}

bool LatencyAlignedVocalMixStage::process(
    const PitchRatioTimeline& timeline,
    std::uint64_t firstOutputSample,
    const float* rawInput,
    const float* correctedAligned,
    float* output,
    int sampleCount,
    float sampleRate,
    const CorrectionMixStage::Settings& settings)
{
    if (!dryScratch_ || !wetScratch_ || !rawInput || !output ||
        sampleCount < 1 || sampleCount > maxBlockSize_)
        return false;

    dryDelay_.process(rawInput, dryScratch_, sampleCount);

    // If the renderer has not produced this block, using the delayed dry
    // signal as both inputs guarantees a clean dry fallback.
    const float* corrected = correctedAligned
        ? correctedAligned : dryScratch_;

    return mixCoordinator_.process(
        timeline, firstOutputSample, dryScratch_, corrected,
        output, sampleCount, sampleRate, settings,
        static_cast<std::uint64_t>(dryDelay_.delaySamples()));
}

void LatencyAlignedVocalMixStage::reset()
{
    dryDelay_.reset();
    mixCoordinator_.reset();
}

} // namespace tunex
