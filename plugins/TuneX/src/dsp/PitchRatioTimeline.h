#pragma once

#include <cstdint>

namespace tunex
{

// Fixed-capacity timeline of synchronized pitch-ratio and wet-permission
// control frames. Queries interpolate only between known absolute timestamps;
// extrapolation is rejected so stale control is never silently reused.
class PitchRatioTimeline
{
public:
    struct Control
    {
        float pitchRatio = 1.0f;
        float regionWet = 0.0f;
    };

    bool configure(std::uint64_t* sampleStorage,
                   float* ratioStorage,
                   float* wetStorage,
                   int capacity);
    bool push(std::uint64_t sample, float pitchRatio, float regionWet);
    bool query(std::uint64_t sample, Control& control) const;
    bool queryMany(const std::uint64_t* samples,
                   int sampleCount,
                   Control* controls,
                   int controlCapacity) const;
    bool queryWetEnvelope(std::uint64_t firstSample,
                          int sampleCount,
                          float* wetOutput,
                          int outputCapacity) const;
    void reset();

    int size() const { return count_; }
    int capacity() const { return capacity_; }
    bool empty() const { return count_ == 0; }

private:
    int physicalIndex(int logicalIndex) const;
    bool interpolate(std::uint64_t sample,
                     int& lowerLogicalIndex,
                     Control& control) const;

    std::uint64_t* samples_ = nullptr;
    float* ratios_ = nullptr;
    float* wet_ = nullptr;
    int capacity_ = 0;
    int oldestIndex_ = 0;
    int count_ = 0;
};

} // namespace tunex
