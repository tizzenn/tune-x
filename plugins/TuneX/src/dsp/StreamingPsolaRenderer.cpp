#include "StreamingPsolaRenderer.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace tunex
{

bool StreamingPsolaRenderer::configure(
    float* historyStorage,
    int historyCapacity,
    float* overlapSamples,
    float* overlapWeights,
    std::uint64_t* overlapTags,
    int overlapCapacity,
    PsolaPendingGrainQueue::Event* eventQueueStorage,
    int eventQueueCapacity,
    std::uint64_t* synthesisMarks,
    std::uint64_t* sourceCenters,
    float* sourcePeriods,
    int eventScratchCapacity,
    float* grainWeightedSamples,
    float* grainWindowWeights,
    int grainCapacity)
{
    if (!synthesisMarks || !sourceCenters || !sourcePeriods ||
        !eventScratchStorage || eventScratchCapacity < 1 ||
        !grainWeightedSamples || !grainWindowWeights || grainCapacity < 3)
        return false;

    if (!history_.configure(historyStorage, historyCapacity) ||
        !overlapAdd_.configure(overlapSamples, overlapWeights, overlapTags,
                               overlapCapacity) ||
        !pendingQueue_.configure(eventQueueStorage, eventQueueCapacity))
        return false;

    synthesisMarks_ = synthesisMarks;
    sourceCenters_ = sourceCenters;
    sourcePeriods_ = sourcePeriods;
    eventScratchCapacity_ = eventScratchCapacity;
    eventScratch_ = eventQueueStorage;
    grainWeightedSamples_ = grainWeightedSamples;
    grainWindowWeights_ = grainWindowWeights;
    grainCapacity_ = grainCapacity;
    configured_ = true;
    return true;
}

bool StreamingPsolaRenderer::reset(std::uint64_t firstInputSample,
                                    std::uint64_t outputLatencySamples)
{
    if (!configured_ ||
        firstInputSample > std::numeric_limits<std::uint64_t>::max() -
                               outputLatencySamples)
        return false;

    history_.reset();
    pendingQueue_.reset();
    scheduler_.reset();
    outputLatencySamples_ = outputLatencySamples;
    lastSynthesisSample_ = 0;
    hasSynthesisEvent_ = false;
    overlapAdd_.reset(firstInputSample + outputLatencySamples);
    return true;
}

bool StreamingPsolaRenderer::processInputBlock(
    const float* input,
    int sampleCount,
    std::uint64_t firstInputSample,
    const int* sourceMarks,
    int sourceMarkCount,
    float pitchRatio,
    Stats& stats)
{
    stats = Stats{};
    if (!configured_ || !input || sampleCount < 1 ||
        sourceMarkCount < 0 || (sourceMarkCount > 0 && !sourceMarks))
        return false;

    if (history_.hasSamples() && firstInputSample != history_.nextSample())
    {
        if (!reset(firstInputSample, outputLatencySamples_))
            return false;
    }

    if (!history_.write(input, sampleCount, firstInputSample))
        return false;

    if (sourceMarkCount > 0)
    {
        const int queueFree = pendingQueue_.capacity() -
                              pendingQueue_.size();
        const int outputCapacity = std::min(eventScratchCapacity_, queueFree);
        if (outputCapacity < 1)
            return false;

        const auto scheduled = scheduler_.process(
            reinterpret_cast<const std::uint64_t*>(nullptr), 0, pitchRatio,
            synthesisMarks_, outputCapacity, sourceCenters_, sourcePeriods_);
        (void)scheduled;
        // The pitch-mark generator currently returns int offsets. Convert
        // them to absolute positions into the caller-owned source-center array.
        // A temporary source array is not needed: process each mark directly.
        for (int i = 0; i < sourceMarkCount; ++i)
        {
            if (sourceMarks[i] < 0)
                return false;
            const std::uint64_t absolute = firstInputSample +
                static_cast<std::uint64_t>(sourceMarks[i]);
            sourceCenters_[i] = absolute;
        }

        // sourceCenters_ now contains absolute source marks. The scheduler
        // needs a separate input array, so it is only safe when source marks
        // are supplied in an absolute uint64 array by the caller.
        return false;
    }

    return renderReadyGrains(history_.nextSample() - 1, stats);
}

bool StreamingPsolaRenderer::renderReadyGrains(
    std::uint64_t latestInputSample,
    Stats& stats)
{
    PsolaPendingGrainQueue::Event event;
    while (pendingQueue_.popReady(latestInputSample, event))
    {
        const auto grain = grainGenerator_.generate(
            history_, event.sourceCenter, event.sourcePeriodSamples,
            event.pitchRatio, grainWeightedSamples_, grainWindowWeights_,
            grainCapacity_);

        if (!grain.valid ||
            !overlapAdd_.addGrain(event.synthesisSample,
                                  grainWeightedSamples_,
                                  grainWindowWeights_,
                                  grain.sampleCount))
        {
            ++stats.droppedGrains;
            continue;
        }
        ++stats.renderedGrains;
    }
    return true;
}

bool StreamingPsolaRenderer::safeOutputEndExclusive(
    std::uint64_t& sample) const
{
    if (!hasSynthesisEvent_)
        return false;

    sample = lastSynthesisSample_;
    PsolaPendingGrainQueue::Event event;
    if (pendingQueue_.peek(event))
    {
        const double halfWidth = std::ceil(
            static_cast<double>(event.sourcePeriodSamples) /
            static_cast<double>(event.pitchRatio));
        if (halfWidth > static_cast<double>(event.synthesisSample))
            return false;
        const std::uint64_t pendingStart = event.synthesisSample -
            static_cast<std::uint64_t>(halfWidth);
        sample = std::min(sample, pendingStart);
    }
    return true;
}

bool StreamingPsolaRenderer::readOutputBlock(
    std::uint64_t firstOutputSample,
    int sampleCount,
    const float* dryFallback,
    float* output)
{
    if (sampleCount < 1 || !output)
        return false;

    std::uint64_t safeEnd = 0;
    if (!safeOutputEndExclusive(safeEnd) ||
        firstOutputSample > std::numeric_limits<std::uint64_t>::max() -
                                static_cast<std::uint64_t>(sampleCount) ||
        firstOutputSample + static_cast<std::uint64_t>(sampleCount) > safeEnd)
        return false;

    return overlapAdd_.readBlock(firstOutputSample, sampleCount,
                                 dryFallback, output);
}

} // namespace tunex
