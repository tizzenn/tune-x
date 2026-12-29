#pragma once

#include "CorrectionMixStage.h"
#include "PitchRatioTimeline.h"

namespace tunex
{

// Applies the absolute-sample consonant/transient permission timeline to
// already latency-aligned dry and corrected blocks before the final mix.
class VocalCorrectionMixCoordinator
{
public:
    bool configure(float* wetScratch, int capacity);

    bool process(const PitchRatioTimeline& timeline,
                 std::uint64_t firstOutputSample,
                 const float* dry,
                 const float* corrected,
                 float* output,
                 int sampleCount,
                 float sampleRate,
                 const CorrectionMixStage::Settings& settings,
                 std::uint64_t controlLatencySamples = 0);

    void reset(float wetAmount = 0.0f);

private:
    float* wetScratch_ = nullptr;
    int capacity_ = 0;
    CorrectionMixStage mixStage_;
};

} // namespace tunex
