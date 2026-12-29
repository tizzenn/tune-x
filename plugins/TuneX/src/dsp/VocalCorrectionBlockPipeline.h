#pragma once

#include "DryDelayLine.h"
#include "PsolaControlCoordinator.h"
#include "VocalCorrectionMixCoordinator.h"

namespace tunex
{

// Top-level mono block pipeline joining streaming PSOLA, absolute control
// lookup, latency-matched dry audio and the final consonant-aware mix.
// All DSP storage is supplied by the caller during configure().
class VocalCorrectionBlockPipeline
{
public:
    struct Result
    {
        bool valid = false;
        bool controlCoverageComplete = false;
        bool rendererReady = false;
        int wetSamplesRead = 0;
        PsolaControlCoordinator::Result control{};
    };

    bool configure(
        float* historyStorage, int historyCapacity,
        float* overlapSamples, float* overlapWeights,
        std::uint64_t* overlapTags, int overlapCapacity,
        PsolaPendingGrainQueue::Event* eventQueueStorage,
        int eventQueueCapacity,
        PsolaPendingGrainQueue::Event* eventScratchStorage,
        std::uint64_t* synthesisMarks, std::uint64_t* sourceCenters,
        float* sourcePeriods, float* eventPitchRatios,
        int eventScratchCapacity,
        float* grainWeightedSamples, float* grainWindowWeights,
        int grainCapacity,
        PitchRatioTimeline::Control* controlScratch,
        float* ratioScratch, float* markWetScratch,
        int controlScratchCapacity,
        float* dryDelayStorage, int dryDelayCapacity,
        int wetLatencySamples,
        float* dryScratch, float* correctedScratch,
        float* wetEnvelopeScratch, int maxBlockSize);

    bool reset(std::uint64_t firstInputSample);
    bool resetRendererAt(std::uint64_t firstInputSample);
    // Reset only pitch-mark phase after an unvoiced gap; preserve the dry
    // delay, source history, pending grains and absolute output timeline.
    bool resetPitchTracking();

    Result processBlock(const PitchRatioTimeline& timeline,
                        const float* input,
                        int sampleCount,
                        std::uint64_t firstInputSample,
                        const std::uint64_t* sourceMarks,
                        int sourceMarkCount,
                        float sampleRate,
                        const CorrectionMixStage::Settings& mixSettings,
                        float* output);

    int latencySamples() const { return wetLatencySamples_; }
    std::uint64_t nextInputSample() const { return expectedInputSample_; }

private:
    StreamingPsolaRenderer renderer_;
    PsolaControlCoordinator controlCoordinator_;
    DryDelayLine dryDelay_;
    VocalCorrectionMixCoordinator mixCoordinator_;

    float* dryScratch_ = nullptr;
    float* correctedScratch_ = nullptr;
    int maxBlockSize_ = 0;
    int wetLatencySamples_ = 0;
    std::uint64_t expectedInputSample_ = 0;
    bool configured_ = false;
    bool timelineReady_ = false;
};

} // namespace tunex
