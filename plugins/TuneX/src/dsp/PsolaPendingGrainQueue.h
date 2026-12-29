#pragma once

#include <cstdint>

namespace tunex
{

// Fixed-capacity FIFO for PSOLA synthesis events waiting for right-hand
// source lookahead. Event order is absolute host-output sample order.
class PsolaPendingGrainQueue
{
public:
    struct Event
    {
        std::uint64_t synthesisSample = 0;
        std::uint64_t sourceCenter = 0;
        float sourcePeriodSamples = 0.0f;
        float pitchRatio = 1.0f;
    };

    enum class EnqueueError
    {
        None,
        InvalidStorage,
        InvalidBatch,
        Capacity,
        InvalidPeriod,
        InvalidRatio,
        OutOfOrder
    };

    struct EnqueueResult
    {
        bool valid = false;
        EnqueueError error = EnqueueError::None;
        int index = -1;
    };

    bool configure(Event* storage, int capacity);
    void reset();
    bool enqueue(const Event* events, int eventCount);
    EnqueueResult enqueueDetailed(const Event* events, int eventCount);
    bool peek(Event& event) const;
    bool popReady(std::uint64_t latestAvailableSourceSample, Event& event);
    int size() const { return count_; }
    bool empty() const { return count_ == 0; }
    int capacity() const { return capacity_; }

private:
    std::uint64_t requiredLastSourceSample(const Event& event) const;

    Event* storage_ = nullptr;
    int capacity_ = 0;
    int readIndex_ = 0;
    int writeIndex_ = 0;
    int count_ = 0;
};

} // namespace tunex
