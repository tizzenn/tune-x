#pragma once

#include "PsolaAudioHistory.h"
#include "PsolaGrainGenerator.h"
#include "PsolaOverlapAddBuffer.h"
#include "PsolaPendingGrainQueue.h"
#include "StreamingPsolaScheduler.h"

#include <cstdint>

namespace tunex
{

// Analysis-mark-driven streaming PSOLA block coordinator. It joins the
// scheduler, source history, pending queue, grain generator and overlap-add
// buffer, but remains independent of the MPC callback and pitch detector.
class StreamingPsolaRenderer
{
public:
    struct Stats
    {
        int scheduledEvents = 0;
        int renderedGrains = 0;
        int droppedGrains = 0;
        int pendingBefore = 0;
        int pendingAfter = 0;
        bool schedulerValid = false;
        bool enqueueSucceeded = false;
        PsolaPendingGrainQueue::EnqueueError enqueueError =
            PsolaPendingGrainQueue::EnqueueError::None;
        int enqueueErrorIndex = -1;
    };

    bool configure(float* historyStorage,
                   int historyCapacity,
                   float* overlapSamples,
                   float* overlapWeights,
                   std::uint64_t* overlapTags,
                   int overlapCapacity,
                   PsolaPendingGrainQueue::Event* eventQueueStorage,
                   int eventQueueCapacity,
                   PsolaPendingGrainQueue::Event* eventScratchStorage,
                   std::uint64_t* synthesisMarks,
                   std::uint64_t* sourceCenters,
                   float* sourcePeriods,
                   float* eventPitchRatios,
                   int eventScratchCapacity,
                   float* grainWeightedSamples,
                   float* grainWindowWeights,
                   int grainCapacity);

    bool reset(std::uint64_t firstInputSample,
               std::uint64_t outputLatencySamples);
    // Clears pitch-mark phase after an unvoiced/discontinuous analysis frame
    // while preserving source history, pending grains and output timeline.
    void resetPitchTracking();

    bool processInputBlock(const float* input,
                           int sampleCount,
                           std::uint64_t firstInputSample,
                           const std::uint64_t* sourceMarks,
                           int sourceMarkCount,
                           float pitchRatio,
                           Stats& stats);

    bool processInputBlockWithRatios(const float* input,
                                     int sampleCount,
                                     std::uint64_t firstInputSample,
                                     const std::uint64_t* sourceMarks,
                                     const float* pitchRatios,
                                     int sourceMarkCount,
                                     Stats& stats);

    bool readOutputBlock(std::uint64_t firstOutputSample,
                         int sampleCount,
                         const float* dryFallback,
                         float* output);

    bool safeOutputEndExclusive(std::uint64_t& sample) const;
    std::uint64_t nextOutputSample() const { return overlapAdd_.nextOutputSample(); }
    int pendingEventCount() const { return pendingQueue_.size(); }

private:
    bool processInputBlockInternal(const float* input,
                                   int sampleCount,
                                   std::uint64_t firstInputSample,
                                   const std::uint64_t* sourceMarks,
                                   const float* pitchRatios,
                                   float constantPitchRatio,
                                   int sourceMarkCount,
                                   Stats& stats);
    bool renderReadyGrains(std::uint64_t latestInputSample, Stats& stats);

    PsolaAudioHistory history_;
    PsolaOverlapAddBuffer overlapAdd_;
    PsolaPendingGrainQueue pendingQueue_;
    StreamingPsolaScheduler scheduler_;
    PsolaGrainGenerator grainGenerator_;

    std::uint64_t* synthesisMarks_ = nullptr;
    std::uint64_t* sourceCenters_ = nullptr;
    float* sourcePeriods_ = nullptr;
    float* eventPitchRatios_ = nullptr;
    int eventScratchCapacity_ = 0;
    PsolaPendingGrainQueue::Event* eventScratch_ = nullptr;

    float* grainWeightedSamples_ = nullptr;
    float* grainWindowWeights_ = nullptr;
    int grainCapacity_ = 0;

    std::uint64_t outputLatencySamples_ = 0;
    std::uint64_t expectedInputSample_ = 0;
    bool hasExpectedInputSample_ = false;
    std::uint64_t lastSynthesisSample_ = 0;
    bool hasSynthesisEvent_ = false;
    bool configured_ = false;
};

} // namespace tunex
