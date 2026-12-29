#include "PsolaOverlapAddBuffer.h"

#include <cmath>
#include <limits>

namespace tunex
{
namespace
{
constexpr float kMinimumWeight = 1.0e-6f;
constexpr std::uint64_t kInvalidTag =
    std::numeric_limits<std::uint64_t>::max();
}

bool PsolaOverlapAddBuffer::configure(float* sampleSums,
                                      float* weightSums,
                                      std::uint64_t* sampleTags,
                                      int capacity)
{
    if (!sampleSums || !weightSums || !sampleTags || capacity < 2)
        return false;

    sampleSums_ = sampleSums;
    weightSums_ = weightSums;
    sampleTags_ = sampleTags;
    capacity_ = capacity;
    timelineReady_ = false;
    for (int i = 0; i < capacity_; ++i)
        sampleTags_[i] = kInvalidTag;
    return true;
}

void PsolaOverlapAddBuffer::reset(std::uint64_t firstOutputSample)
{
    if (!sampleSums_ || !weightSums_ || !sampleTags_ || capacity_ < 2)
    {
        timelineReady_ = false;
        return;
    }

    for (int i = 0; i < capacity_; ++i)
    {
        sampleSums_[i] = 0.0f;
        weightSums_[i] = 0.0f;
        sampleTags_[i] = kInvalidTag;
    }
    nextOutputSample_ = firstOutputSample;
    timelineReady_ = true;
}

bool PsolaOverlapAddBuffer::addGrain(
    std::uint64_t centerSample,
    const float* weightedSamples,
    const float* windowWeights,
    int sampleCount)
{
    if (!timelineReady_ || !weightedSamples || !windowWeights ||
        sampleCount < 1 || (sampleCount % 2) == 0)
        return false;

    const std::uint64_t halfWidth =
        static_cast<std::uint64_t>(sampleCount / 2);
    if (centerSample < halfWidth)
        return false;

    const std::uint64_t first = centerSample - halfWidth;
    if (first < nextOutputSample_ ||
        first > std::numeric_limits<std::uint64_t>::max() -
                    static_cast<std::uint64_t>(sampleCount))
        return false;

    const std::uint64_t end = first +
                              static_cast<std::uint64_t>(sampleCount);
    if (end - nextOutputSample_ > static_cast<std::uint64_t>(capacity_))
        return false;

    for (int i = 0; i < sampleCount; ++i)
    {
        if (!std::isfinite(weightedSamples[i]) ||
            !std::isfinite(windowWeights[i]) || windowWeights[i] < 0.0f)
            return false;
    }

    for (int i = 0; i < sampleCount; ++i)
    {
        const std::uint64_t absolute = first +
                                       static_cast<std::uint64_t>(i);
        const int slot = static_cast<int>(
            absolute % static_cast<std::uint64_t>(capacity_));
        if (sampleTags_[slot] != absolute)
        {
            sampleTags_[slot] = absolute;
            sampleSums_[slot] = 0.0f;
            weightSums_[slot] = 0.0f;
        }

        sampleSums_[slot] += weightedSamples[i];
        weightSums_[slot] += windowWeights[i];
    }
    return true;
}

bool PsolaOverlapAddBuffer::readBlock(std::uint64_t firstSample,
                                      int sampleCount,
                                      const float* dryFallback,
                                      float* output)
{
    if (!timelineReady_ || !output || sampleCount < 1 ||
        firstSample != nextOutputSample_ ||
        static_cast<std::uint64_t>(sampleCount) >
            std::numeric_limits<std::uint64_t>::max() - firstSample)
        return false;

    for (int i = 0; i < sampleCount; ++i)
    {
        const std::uint64_t absolute = firstSample +
                                       static_cast<std::uint64_t>(i);
        const int slot = static_cast<int>(
            absolute % static_cast<std::uint64_t>(capacity_));

        if (sampleTags_[slot] == absolute &&
            weightSums_[slot] > kMinimumWeight)
        {
            output[i] = sampleSums_[slot] / weightSums_[slot];
        }
        else
        {
            output[i] = dryFallback ? dryFallback[i] : 0.0f;
        }

        if (sampleTags_[slot] == absolute)
        {
            sampleSums_[slot] = 0.0f;
            weightSums_[slot] = 0.0f;
            sampleTags_[slot] = kInvalidTag;
        }
    }

    nextOutputSample_ += static_cast<std::uint64_t>(sampleCount);
    return true;
}

} // namespace tunex
