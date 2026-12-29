#include "VocalCorrectionBlockPipeline.h"

#include <algorithm>
#include <limits>

namespace tunex
{

bool VocalCorrectionBlockPipeline::configure(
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
    float* wetEnvelopeScratch, int maxBlockSize)
{
    configured_ = false;
    if (wetLatencySamples < 0 || !dryScratch || !correctedScratch ||
        dryScratch == correctedScratch || !wetEnvelopeScratch ||
        maxBlockSize < 1 ||
        !renderer_.configure(
            historyStorage, historyCapacity,
            overlapSamples, overlapWeights, overlapTags, overlapCapacity,
            eventQueueStorage, eventQueueCapacity, eventScratchStorage,
            synthesisMarks, sourceCenters, sourcePeriods, eventPitchRatios,
            eventScratchCapacity, grainWeightedSamples, grainWindowWeights,
            grainCapacity) ||
        !controlCoordinator_.configure(controlScratch, ratioScratch,
                                       markWetScratch, controlScratchCapacity) ||
        !dryDelay_.configure(dryDelayStorage, dryDelayCapacity,
                             wetLatencySamples) ||
        !mixCoordinator_.configure(wetEnvelopeScratch, maxBlockSize))
        return false;

    dryScratch_ = dryScratch;
    correctedScratch_ = correctedScratch;
    maxBlockSize_ = maxBlockSize;
    wetLatencySamples_ = wetLatencySamples;
    configured_ = true;
    return true;
}

bool VocalCorrectionBlockPipeline::reset(std::uint64_t firstInputSample)
{
    if (!configured_ ||
        firstInputSample > std::numeric_limits<std::uint64_t>::max() -
                               static_cast<std::uint64_t>(wetLatencySamples_))
        return false;

    if (!renderer_.reset(firstInputSample,
                         static_cast<std::uint64_t>(wetLatencySamples_)))
        return false;
    dryDelay_.reset();
    mixCoordinator_.reset();
    expectedInputSample_ = firstInputSample;
    timelineReady_ = true;
    return true;
}

bool VocalCorrectionBlockPipeline::resetRendererAt(
    std::uint64_t firstInputSample)
{
    if (!configured_ ||
        firstInputSample > std::numeric_limits<std::uint64_t>::max() -
                               static_cast<std::uint64_t>(wetLatencySamples_))
        return false;
    if (!renderer_.reset(firstInputSample,
                         static_cast<std::uint64_t>(wetLatencySamples_)))
        return false;
    mixCoordinator_.reset();
    expectedInputSample_ = firstInputSample;
    timelineReady_ = true;
    return true;
}

bool VocalCorrectionBlockPipeline::resetPitchTracking()
{
    if (!configured_)
        return false;
    renderer_.resetPitchTracking();
    mixCoordinator_.reset();
    return true;
}

VocalCorrectionBlockPipeline::Result
VocalCorrectionBlockPipeline::processBlock(
    const PitchRatioTimeline& timeline,
    const float* input,
    int sampleCount,
    std::uint64_t firstInputSample,
    const std::uint64_t* sourceMarks,
    int sourceMarkCount,
    float sampleRate,
    const CorrectionMixStage::Settings& mixSettings,
    float* output)
{
    Result result;
    if (!configured_ || !timelineReady_ || !input || !output ||
        sampleCount < 1 || sampleCount > maxBlockSize_ ||
        firstInputSample != expectedInputSample_ ||
        firstInputSample > std::numeric_limits<std::uint64_t>::max() -
                               static_cast<std::uint64_t>(sampleCount))
        return result;

    dryDelay_.process(input, dryScratch_, sampleCount);
    for (int i = 0; i < sampleCount; ++i)
        correctedScratch_[i] = dryScratch_[i];

    result.control = controlCoordinator_.processInputBlock(
        renderer_, timeline, input, sampleCount, firstInputSample,
        sourceMarks, sourceMarkCount);

    if (result.control.valid)
    {
        std::uint64_t safeEnd = 0;
        if (renderer_.safeOutputEndExclusive(safeEnd))
        {
            result.rendererReady = true;
            const std::uint64_t blockEnd =
                firstInputSample + static_cast<std::uint64_t>(sampleCount);
            std::uint64_t cursor = renderer_.nextOutputSample();

            // If lookahead made an earlier range safe only after its host
            // deadline, discard that stale range before reading this block.
            int discardChunks = 0;
            while (cursor < firstInputSample && cursor < safeEnd &&
                   discardChunks < 4)
            {
                const std::uint64_t remaining =
                    firstInputSample - cursor;
                const std::uint64_t available = safeEnd - cursor;
                const int discardCount = static_cast<int>(std::min<
                    std::uint64_t>(static_cast<std::uint64_t>(maxBlockSize_),
                                   std::min(remaining, available)));
                if (discardCount < 1 ||
                    !renderer_.readOutputBlock(cursor, discardCount,
                                               nullptr, correctedScratch_))
                    break;
                cursor = renderer_.nextOutputSample();
                ++discardChunks;
            }

            // Discarding an expired range reused correctedScratch_; restore
            // the dry fallback before rendering the current host-time slice.
            for (int i = 0; i < sampleCount; ++i)
                correctedScratch_[i] = dryScratch_[i];

            if (cursor >= firstInputSample && cursor < blockEnd &&
                cursor < safeEnd)
            {
                const std::uint64_t renderEnd = std::min(blockEnd, safeEnd);
                const int renderCount =
                    static_cast<int>(renderEnd - cursor);
                const int offset =
                    static_cast<int>(cursor - firstInputSample);
                if (renderCount > 0 &&
                    renderer_.readOutputBlock(
                        cursor, renderCount, dryScratch_ + offset,
                        correctedScratch_ + offset))
                    result.wetSamplesRead = renderCount;
                else
                    result.rendererReady = false;
            }
        }
    }

    result.controlCoverageComplete = mixCoordinator_.process(
        timeline, firstInputSample, dryScratch_, correctedScratch_,
        output, sampleCount, sampleRate, mixSettings,
        static_cast<std::uint64_t>(wetLatencySamples_));

    expectedInputSample_ = firstInputSample +
                           static_cast<std::uint64_t>(sampleCount);
    result.valid = result.control.valid;

    // A renderer/control failure must not leave queued grains or scheduler
    // phase to contaminate later blocks. Keep the dry delay continuous while
    // restarting only the wet renderer at the next absolute input sample.
    if (!result.control.valid)
    {
        renderer_.reset(expectedInputSample_,
                        static_cast<std::uint64_t>(wetLatencySamples_));
        mixCoordinator_.reset();
        result.rendererReady = false;
        result.wetSamplesRead = 0;
    }
    return result;
}

} // namespace tunex
