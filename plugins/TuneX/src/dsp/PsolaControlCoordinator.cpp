#include "PsolaControlCoordinator.h"

namespace tunex
{

bool PsolaControlCoordinator::configure(
    PitchRatioTimeline::Control* controlScratch,
    float* ratioScratch,
    float* wetScratch,
    int capacity)
{
    if (!controlScratch || !ratioScratch || !wetScratch || capacity < 1)
        return false;
    controls_ = controlScratch;
    ratios_ = ratioScratch;
    wet_ = wetScratch;
    capacity_ = capacity;
    return true;
}

PsolaControlCoordinator::Result PsolaControlCoordinator::processInputBlock(
    StreamingPsolaRenderer& renderer,
    const PitchRatioTimeline& timeline,
    const float* input,
    int sampleCount,
    std::uint64_t firstInputSample,
    const std::uint64_t* sourceMarks,
    int sourceMarkCount)
{
    Result result;
    if (!controls_ || !ratios_ || !wet_ || capacity_ < 1 ||
        !input || sampleCount < 1 || sourceMarkCount < 0 ||
        sourceMarkCount > capacity_ ||
        (sourceMarkCount > 0 && !sourceMarks))
        return result;

    if (sourceMarkCount == 0)
    {
        result.valid = renderer.processInputBlock(
            input, sampleCount, firstInputSample, nullptr, 0, 1.0f,
            result.rendererStats);
        result.controlsAvailable = true;
        return result;
    }

    bool allAvailable = true;
    for (int i = 0; i < sourceMarkCount; ++i)
    {
        const bool available = timeline.query(sourceMarks[i], controls_[i]);
        if (available)
        {
            ratios_[i] = controls_[i].pitchRatio;
            wet_[i] = controls_[i].regionWet;
            ++result.availableControlCount;
        }
        else
        {
            ratios_[i] = 1.0f;
            wet_[i] = 0.0f;
            allAvailable = false;
        }
    }

    result.controlsAvailable = allAvailable;
    result.valid = renderer.processInputBlockWithRatios(
        input, sampleCount, firstInputSample, sourceMarks,
        ratios_, sourceMarkCount, result.rendererStats);
    result.markCount = result.valid ? sourceMarkCount : 0;
    return result;
}

} // namespace tunex
