#include "PsolaPendingGrainQueue.h"

#include <cmath>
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

bool PsolaPendingGrainQueue::validEvent(const Event& event) const
{
    return std::isfinite(event.sourcePeriodSamples) &&
           std::isfinite(event.pitchRatio) &&
           event.sourcePeriodSamples >= 4.0f &&
           event.pitchRatio >= 0.25f && event.pitchRatio <= 4.0f;
}

std::uint64_t PsolaPendingGrainQueue::requiredLastSourceSample(
    const Event& event) const
{
    const double halfWidth = std::ceil(
        static_cast<double>(event.sourcePeriodSamples) /
        static_cast<double>(event.pitchRatio));
    const double radius = halfWidth *
                          static_cast<double>(event.pitchRatio);
    const double last = static_cast<double>(event.sourceCenter) + radius;
    if (last >= static_cast<double>(
                    std::numeric_limits<std::uint64_t>::max()))
        return std::numeric_limits<std::uint64_t>::max();
    return static_cast<std::uint64_t>(std::ceil(last));
}

bool PsolaPendingGrainQueue::enqueue(const Event* events, int eventCount)
{
    if (!storage_ || capacity_ < 1 || !events || eventCount < 1 ||
        eventCount > capacity_ - count_)
        return false;

    std::uint64_t previousSynthesis = 0;
    bool hasPrevious = count_ > 0;
    if (hasPrevious)
    {
        const int lastIndex = (writeIndex_ + capacity_ - 1) % capacity_;
        previousSynthesis = storage_[lastIndex].synthesisSample;
    }

    for (int i = 0; i < eventCount; ++i)
    {
        if (!validEvent(events[i]) ||
            (hasPrevious && events[i].synthesisSample < previousSynthesis))
            return false;
        previousSynthesis = events[i].synthesisSample;
        hasPrevious = true;
    }

    for (int i = 0; i < eventCount; ++i)
    {
        storage_[writeIndex_] = events[i];
        writeIndex_ = (writeIndex_ + 1) % capacity_;
        ++count_;
    }
    return true;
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
