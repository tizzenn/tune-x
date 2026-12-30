#include "PsolaPendingGrainQueue.h"

#include <cmath>
#include <algorithm>
#include <limits>

namespace tunex
{

bool PsolaPendingGrainQueue::configure(Event* storage, int capacity)
{
    if (!storage || capacity < 1)
        return false;
    storage_ = storage;
    capacity_ = capacity;
    reset();
    return true;
}

void PsolaPendingGrainQueue::reset()
{
    readIndex_ = 0;
    writeIndex_ = 0;
    count_ = 0;
}

PsolaPendingGrainQueue::EnqueueResult
PsolaPendingGrainQueue::enqueueDetailed(const Event* events, int eventCount)
{
    EnqueueResult result;
    if (!storage_ || capacity_ < 1)
    {
        result.error = EnqueueError::InvalidStorage;
        return result;
    }
    if (!events || eventCount < 1)
    {
        result.error = EnqueueError::InvalidBatch;
        return result;
    }
    if (eventCount > capacity_ - count_)
    {
        result.error = EnqueueError::Capacity;
        return result;
    }

    std::uint64_t previousSynthesis = 0;
    bool hasPrevious = count_ > 0;
    if (hasPrevious)
    {
        const int lastIndex = (writeIndex_ + capacity_ - 1) % capacity_;
        previousSynthesis = storage_[lastIndex].synthesisSample;
    }

    for (int i = 0; i < eventCount; ++i)
    {
        if (!std::isfinite(events[i].sourcePeriodSamples) ||
            events[i].sourcePeriodSamples < 4.0f)
        {
            result.error = EnqueueError::InvalidPeriod;
            result.index = i;
            return result;
        }
        if (!std::isfinite(events[i].pitchRatio) ||
            events[i].pitchRatio < 0.25f || events[i].pitchRatio > 4.0f)
        {
            result.error = EnqueueError::InvalidRatio;
            result.index = i;
            return result;
        }
        if (hasPrevious && events[i].synthesisSample < previousSynthesis)
        {
            result.error = EnqueueError::OutOfOrder;
            result.index = i;
            return result;
        }
        previousSynthesis = events[i].synthesisSample;
        hasPrevious = true;
    }

    for (int i = 0; i < eventCount; ++i)
    {
        storage_[writeIndex_] = events[i];
        writeIndex_ = (writeIndex_ + 1) % capacity_;
        ++count_;
    }

    result.valid = true;
    result.error = EnqueueError::None;
    result.index = eventCount;
    return result;
}

bool PsolaPendingGrainQueue::enqueue(const Event* events, int eventCount)
{
    return enqueueDetailed(events, eventCount).valid;
}

std::uint64_t PsolaPendingGrainQueue::requiredLastSourceSample(
    const Event& event) const
{
    const double synthesisPeriod =
        static_cast<double>(event.sourcePeriodSamples) /
        static_cast<double>(event.pitchRatio);
    const double halfWidth = std::ceil(std::max(
        0.5 * static_cast<double>(event.sourcePeriodSamples),
        synthesisPeriod));
    if (halfWidth >= static_cast<double>(
                         std::numeric_limits<std::uint64_t>::max() -
                         event.sourceCenter))
        return std::numeric_limits<std::uint64_t>::max();
    return event.sourceCenter + static_cast<std::uint64_t>(halfWidth);
}

bool PsolaPendingGrainQueue::peek(Event& event) const
{
    if (count_ == 0)
        return false;
    event = storage_[readIndex_];
    return true;
}

bool PsolaPendingGrainQueue::popReady(
    std::uint64_t latestAvailableSourceSample,
    Event& event)
{
    if (count_ == 0)
        return false;

    const Event& candidate = storage_[readIndex_];
    if (latestAvailableSourceSample <
        requiredLastSourceSample(candidate))
        return false;

    event = candidate;
    readIndex_ = (readIndex_ + 1) % capacity_;
    --count_;
    return true;
}

} // namespace tunex
