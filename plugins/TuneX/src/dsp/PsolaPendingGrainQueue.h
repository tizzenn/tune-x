#pragma once

#include <cstdint>

namespace tunex
{

// Fixed-capacity FIFO for synthesis events whose source grains are not yet
// available because their right-hand source lookahead has not arrived.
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

    bool configure(Event* storage, int capacity);
    void reset();

    // Events must arrive in nondecreasing synthesis-sample order.
    bool enqueue(const Event* events, int eventCount);

    // Returns the oldest event only when its complete right-hand source grain
    // is available at latestAvailableSourceSample (inclusive).
    bool peek(Event& event) const;
    bool popReady(std::uint64_t latestAvailableSourceSample, Event& event);

    int size() const { return count_; }
    int capacity() const { return capacity_; }
    bool empty() const { return count_ == 0; }

private:
    bool validEvent(const Event& event) const;
    std::uint64_t requiredLastSourceSample(const Event& event) const;

    Event* storage_ = nullptr;
    int capacity_ = 0;
    int readIndex_ = 0;
    int writeIndex_ = 0;
    int count_ = 0;
};

} // namespace tunex
