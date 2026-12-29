#include "PitchRatioTimeline.h"

#include <cmath>

namespace tunex
{

bool PitchRatioTimeline::configure(std::uint64_t* sampleStorage,
                                   float* ratioStorage,
                                   float* wetStorage,
                                   int capacity)
{
    if (!sampleStorage || !ratioStorage || !wetStorage || capacity < 2)
        return false;
    samples_ = sampleStorage;
    ratios_ = ratioStorage;
    wet_ = wetStorage;
    capacity_ = capacity;
    reset();
    return true;
}

bool PitchRatioTimeline::push(std::uint64_t sample,
                              float pitchRatio,
                              float regionWet)
{
    if (!samples_ || !ratios_ || !wet_ || capacity_ < 2 ||
        !std::isfinite(pitchRatio) || pitchRatio < 0.25f ||
        pitchRatio > 4.0f || !std::isfinite(regionWet) ||
        regionWet < 0.0f || regionWet > 1.0f)
        return false;

    if (count_ > 0)
    {
        const int newest = physicalIndex(count_ - 1);
        if (sample <= samples_[newest])
            return false;
    }

    int slot = 0;
    if (count_ < capacity_)
    {
        slot = physicalIndex(count_);
        ++count_;
    }
    else
    {
        slot = oldestIndex_;
        oldestIndex_ = (oldestIndex_ + 1) % capacity_;
    }

    samples_[slot] = sample;
    ratios_[slot] = pitchRatio;
    wet_[slot] = regionWet;
    return true;
}

bool PitchRatioTimeline::query(std::uint64_t sample, Control& control) const
{
    if (count_ < 2)
        return false;

    for (int i = 0; i < count_ - 1; ++i)
    {
        const int lower = physicalIndex(i);
        const int upper = physicalIndex(i + 1);
        if (sample < samples_[lower])
            return false;
        if (sample > samples_[upper])
            continue;

        if (sample == samples_[lower])
        {
            control.pitchRatio = ratios_[lower];
            control.regionWet = wet_[lower];
            return true;
        }
        if (sample == samples_[upper])
        {
            control.pitchRatio = ratios_[upper];
            control.regionWet = wet_[upper];
            return true;
        }

        const std::uint64_t span = samples_[upper] - samples_[lower];
        if (span == 0)
            return false;
        const double t = static_cast<double>(sample - samples_[lower]) /
                         static_cast<double>(span);
        const double lowerLog = std::log2(static_cast<double>(ratios_[lower]));
        const double upperLog = std::log2(static_cast<double>(ratios_[upper]));
        control.pitchRatio = static_cast<float>(
            std::exp2(lowerLog + (upperLog - lowerLog) * t));
        control.regionWet = static_cast<float>(
            static_cast<double>(wet_[lower]) +
            (static_cast<double>(wet_[upper]) - wet_[lower]) * t);
        return true;
    }
    return false;
}

void PitchRatioTimeline::reset()
{
    oldestIndex_ = 0;
    count_ = 0;
}

int PitchRatioTimeline::physicalIndex(int logicalIndex) const
{
    return (oldestIndex_ + logicalIndex) % capacity_;
}

} // namespace tunex
