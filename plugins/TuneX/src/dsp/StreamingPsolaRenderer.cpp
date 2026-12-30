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
    PsolaPendingGrainQueue::Event* eventScratchStorage,
    std::uint64_t* synthesisMarks,
    std::uint64_t* sourceCenters,
    float* sourcePeriods,
    float* eventPitchRatios,
    int eventScratchCapacity,
    float* grainWeightedSamples,
    float* grainWindowWeights,
    int grainCapacity)
{
    if (!synthesisMarks || !sourceCenters || !sourcePeriods ||
        !eventPitchRatios || !eventScratchStorage ||
        eventScratchStorage == eventQueueStorage || eventScratchCapacity < 1 ||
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
    eventPitchRatios_ = eventPitchRatios;
    eventScratchCapacity_ = eventScratchCapacity;
    eventScratch_ = eventScratchStorage;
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
    expectedInputSample_ = firstInputSample;
    hasExpectedInputSample_ = true;
    lastSynthesisSample_ = 0;
    hasSynthesisEvent_ = false;
    // The overlap-add ring uses host output-time indices. Wet synthesis events are shifted by outputLatencySamples_; the ring begins at the current host sample.
    overlapAdd_.reset(firstInputSample);
    return true;
}

void StreamingPsolaRenderer::resetPitchTracking()
{
    if (!configured_)
        return;
    scheduler_.reset();
    pendingQueue_.reset();
    lastSynthesisSample_ = 0;
    hasSynthesisEvent_ = false;
}

bool StreamingPsolaRenderer::processInputBlock(
    const float* input,
    int sampleCount,
    std::uint64_t firstInputSample,
    const std::uint64_t* sourceMarks,
    int sourceMarkCount,
    float pitchRatio,
    Stats& stats)
{
    return processInputBlockInternal(input, sampleCount, firstInputSample,
                                     sourceMarks, nullptr, pitchRatio,
                                     sourceMarkCount, stats);
}

bool StreamingPsolaRenderer::processInputBlockWithRatios(
    const float* input,
    int sampleCount,
    std::uint64_t firstInputSample,
    const std::uint64_t* sourceMarks,
    const float* pitchRatios,
    int sourceMarkCount,
    Stats& stats)
{
    if (sourceMarkCount > 0 && !pitchRatios)
    {
        stats = Stats{};
        return false;
    }
    return processInputBlockInternal(input, sampleCount, firstInputSample,
                                     sourceMarks, pitchRatios, 1.0f,
                                     sourceMarkCount, stats);
}

bool StreamingPsolaRenderer::processInputBlockInternal(
    const float* input,
    int sampleCount,
    std::uint64_t firstInputSample,
    const std::uint64_t* sourceMarks,
    const float* pitchRatios,
    float constantPitchRatio,
    int sourceMarkCount,
    Stats& stats)
{
    stats = Stats{};
    if (!configured_ || !input || sampleCount < 1 ||
        sourceMarkCount < 0 ||
        (sourceMarkCount > 0 && (!sourceMarks ||
                                 (pitchRatios == nullptr &&
                                  (!std::isfinite(constantPitchRatio) ||
                                   constantPitchRatio < StreamingPsolaScheduler::MinPitchRatio ||
                                   constantPitchRatio > StreamingPsolaScheduler::MaxPitchRatio)))))
        return false;

    if (!hasExpectedInputSample_ || firstInputSample != expectedInputSample_)
    {
        if (!reset(firstInputSample, outputLatencySamples_))
            return false;
    }

    if (!history_.write(input, sampleCount, firstInputSample))
        return false;
    expectedInputSample_ = history_.nextSample();

    if (sourceMarkCount > 0)
    {
        stats.pendingBefore = pendingQueue_.size();
        const int queueFree = pendingQueue_.capacity() -
                              pendingQueue_.size();
        const int outputCapacity = std::min(eventScratchCapacity_, queueFree);
        if (outputCapacity < 1)
            return false;

        const auto scheduled = pitchRatios
            ? scheduler_.processWithRatios(
                  sourceMarks, pitchRatios, sourceMarkCount,
                  synthesisMarks_, outputCapacity, sourceCenters_,
                  sourcePeriods_, eventPitchRatios_)
            : scheduler_.process(
                  sourceMarks, sourceMarkCount, constantPitchRatio,
                  synthesisMarks_, outputCapacity, sourceCenters_,
                  sourcePeriods_);
        stats.schedulerValid = scheduled.valid;
        if (!scheduled.valid)
            return false;

        stats.scheduledEvents = scheduled.markCount;
        for (int i = 0; i < scheduled.markCount; ++i)
        {
            if (synthesisMarks_[i] >
                std::numeric_limits<std::uint64_t>::max() -
                    outputLatencySamples_)
                return false;

            eventScratch_[i].synthesisSample =
                synthesisMarks_[i] + outputLatencySamples_;
            eventScratch_[i].sourceCenter = sourceCenters_[i];
            eventScratch_[i].sourcePeriodSamples = sourcePeriods_[i];
            eventScratch_[i].pitchRatio = pitchRatios
                ? eventPitchRatios_[i] : constantPitchRatio;
        }

        if (scheduled.markCount > 0)
        {
            const auto enqueueResult = pendingQueue_.enqueueDetailed(
                eventScratch_, scheduled.markCount);
            stats.enqueueError = enqueueResult.error;
            stats.enqueueErrorIndex = enqueueResult.index;
            if (!enqueueResult.valid)
            {
                stats.enqueueSucceeded = false;
                stats.pendingAfter = pendingQueue_.size();
                return false;
            }
            stats.enqueueSucceeded = true;
            lastSynthesisSample_ =
                eventScratch_[scheduled.markCount - 1].synthesisSample;
            hasSynthesisEvent_ = true;
        }
    }

    const bool rendered = renderReadyGrains(history_.nextSample() - 1, stats);
    stats.pendingAfter = pendingQueue_.size();
    return rendered;
}

bool StreamingPsolaRenderer::renderReadyGrains(
    std::uint64_t latestInputSample,
    Stats& stats)
{
    PsolaPendingGrainQueue::Event event;
    while (pendingQueue_.popReady(latestInputSample, event))
    {
        const double synthesisPeriod =
            static_cast<double>(event.sourcePeriodSamples) /
            static_cast<double>(event.pitchRatio);
        const auto requiredHalfWidth = static_cast<std::uint64_t>(std::ceil(
            std::max(0.5 * static_cast<double>(event.sourcePeriodSamples),
                     synthesisPeriod)));
        // At stream startup (or immediately after a discontinuity), a
        // nearest source epoch may not yet have enough left-hand history.
        // Leave that initial region dry rather than failing the audio block.
        if (event.sourceCenter < history_.oldestSample() ||
            event.sourceCenter - history_.oldestSample() < requiredHalfWidth)
        {
            ++stats.droppedGrains;
            continue;
        }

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
            // A scheduled grain that cannot be rendered despite having
            // sufficient history indicates a real renderer error.
            ++stats.droppedGrains;
            return false;
        }
        ++stats.renderedGrains;
    }
    return true;
}

bool StreamingPsolaRenderer::safeOutputEndExclusive(
    std::uint64_t& sample) const
{
    if (!hasExpectedInputSample_)
        return false;

    if (!hasSynthesisEvent_)
    {
        sample = expectedInputSample_;
        return true;
    }

    sample = lastSynthesisSample_;
    PsolaPendingGrainQueue::Event event;
    if (pendingQueue_.peek(event))
    {
        const double synthesisPeriod =
            static_cast<double>(event.sourcePeriodSamples) /
            static_cast<double>(event.pitchRatio);
        const double halfWidth = std::ceil(std::max(
            0.5 * static_cast<double>(event.sourcePeriodSamples),
            synthesisPeriod));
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
