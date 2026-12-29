#include "PitchRatioTimeline.h"

#include <cmath>
#include <limits>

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

bool PitchRatioTimeline::interpolate(std::uint64_t sample,
                                     int& lowerLogicalIndex,
                                     Control& control) const
{
    if (count_ < 2)
        return false;

    while (lowerLogicalIndex < count_ - 1)
    {
        const int lower = physicalIndex(lowerLogicalIndex);
        const int upper = physicalIndex(lowerLogicalIndex + 1);
        if (sample > samples_[upper])
        {
            ++lowerLogicalIndex;
            continue;
        }
        if (sample < samples_[lower])
            return false;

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

bool PitchRatioTimeline::query(std::uint64_t sample, Control& control) const
{
    int lower = 0;
    return interpolate(sample, lower, control);
}

bool PitchRatioTimeline::queryMany(const std::uint64_t* samples,
                                   int sampleCount,
                                   Control* controls,
                                   int controlCapacity) const
{
    if (!samples || !controls || sampleCount < 1 ||
        controlCapacity < sampleCount || count_ < 2)
        return false;

    for (int i = 1; i < sampleCount; ++i)
        if (samples[i] <= samples[i - 1])
            return false;

    int lower = 0;
    Control scratch;
    for (int i = 0; i < sampleCount; ++i)
        if (!interpolate(samples[i], lower, scratch))
            return false;

    lower = 0;
    for (int i = 0; i < sampleCount; ++i)
        if (!interpolate(samples[i], lower, controls[i]))
            return false;
    return true;
}

bool PitchRatioTimeline::queryWetEnvelope(std::uint64_t firstSample,
                                          int sampleCount,
                                          float* wetOutput,
                                          int outputCapacity) const
{
    if (!wetOutput || sampleCount < 1 || outputCapacity < sampleCount ||
        count_ < 2 ||
        static_cast<std::uint64_t>(sampleCount - 1) >
            std::numeric_limits<std::uint64_t>::max() - firstSample)
        return false;

    int lower = 0;
    Control control;
    for (int i = 0; i < sampleCount; ++i)
        if (!interpolate(firstSample + static_cast<std::uint64_t>(i),
                         lower, control))
            return false;

    lower = 0;
    for (int i = 0; i < sampleCount; ++i)
    {
        if (!interpolate(firstSample + static_cast<std::uint64_t>(i),
                         lower, control))
            return false;
        wetOutput[i] = control.regionWet;
    }
    return true;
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
