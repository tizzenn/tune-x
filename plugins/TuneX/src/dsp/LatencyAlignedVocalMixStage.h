#pragma once

#include "DryDelayLine.h"
#include "VocalCorrectionMixCoordinator.h"

namespace tunex
{

// Final insert stage for a renderer whose wet output is already aligned to
// the host output timeline. Delays the raw dry path by the measured wet
// latency, then applies the absolute-sample region envelope and global Mix.
class LatencyAlignedVocalMixStage
{
public:
    bool configure(float* dryDelayStorage,
                   int dryDelayCapacity,
                   int wetLatencySamples,
                   float* dryScratch,
                   float* wetScratch,
                   int maxBlockSize);

    bool process(const PitchRatioTimeline& timeline,
                 std::uint64_t firstOutputSample,
                 const float* rawInput,
                 const float* correctedAligned,
                 float* output,
                 int sampleCount,
                 float sampleRate,
                 const CorrectionMixStage::Settings& settings);

    void reset();

    int latencySamples() const { return dryDelay_.delaySamples(); }

private:
    DryDelayLine dryDelay_;
    float* dryScratch_ = nullptr;
    float* wetScratch_ = nullptr;
    int maxBlockSize_ = 0;
    VocalCorrectionMixCoordinator mixCoordinator_;
};

} // namespace tunex
