#pragma once

#include "PitchRatioTimeline.h"
#include "StreamingPsolaRenderer.h"

namespace tunex
{

// Applies the absolute control timeline to each source landmark before
// scheduling. Missing control at an individual mark degrades only that mark
// to unity ratio and zero wet permission; valid neighboring marks are kept.
class PsolaControlCoordinator
{
public:
    struct Result
    {
        bool valid = false;
        bool controlsAvailable = false;
        int availableControlCount = 0;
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
