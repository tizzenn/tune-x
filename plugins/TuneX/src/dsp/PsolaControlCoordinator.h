#pragma once

#include "PitchRatioTimeline.h"
#include "StreamingPsolaRenderer.h"

namespace tunex
{

// Applies the absolute control timeline to each source landmark before
// scheduling. Missing control history degrades safely to unity-ratio events;
// the caller must keep the corresponding wet permission at zero.
class PsolaControlCoordinator
{
public:
    struct Result
    {
        bool valid = false;
        bool controlsAvailable = false;
        int markCount = 0;
        StreamingPsolaRenderer::Stats rendererStats{};
    };

    bool configure(PitchRatioTimeline::Control* controlScratch,
                   float* ratioScratch,
                   float* wetScratch,
                   int capacity);

    Result processInputBlock(StreamingPsolaRenderer& renderer,
                             const PitchRatioTimeline& timeline,
                             const float* input,
                             int sampleCount,
                             std::uint64_t firstInputSample,
                             const std::uint64_t* sourceMarks,
                             int sourceMarkCount);

private:
    PitchRatioTimeline::Control* controls_ = nullptr;
    float* ratios_ = nullptr;
    float* wet_ = nullptr;
    int capacity_ = 0;
};

} // namespace tunex
