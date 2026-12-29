#include "AnalysisScheduler.h"

#include <algorithm>

namespace tunex
{

AnalysisScheduler::AnalysisScheduler(int windowSize, int hopSize)
{
    windowSize_ = std::max(32, std::min(windowSize, kMaxWindowSize));
    hopSize_ = std::max(1, std::min(hopSize, windowSize_));
}

bool AnalysisScheduler::push(float sample)
{
    return push(sample, nullptr);
}

bool AnalysisScheduler::push(float sample, WindowTiming* timing)
{
    if (timing != nullptr)
        *timing = WindowTiming{};

    ring_[writeIndex_] = sample;
    ++totalSamplesPushed_;
    writeIndex_ = (writeIndex_ + 1) % windowSize_;

    if (filled_ < windowSize_)
    {
        ++filled_;
        if (filled_ == windowSize_)
        {
            samplesSinceWindow_ = 0;
            if (timing != nullptr)
            {
                timing->endSample = totalSamplesPushed_ - 1;
                timing->startSample = timing->endSample - static_cast<std::uint64_t>(windowSize_ - 1);
                timing->centerSample = timing->startSample + static_cast<std::uint64_t>((windowSize_ - 1) / 2);
                timing->sequence = windowsEmitted_;
                timing->valid = true;
            }
            ++windowsEmitted_;
            return true;
        }
        return false;
    }

    ++samplesSinceWindow_;
    if (samplesSinceWindow_ >= hopSize_)
    {
        samplesSinceWindow_ = 0;
        if (timing != nullptr)
        {
            timing->endSample = totalSamplesPushed_ - 1;
            timing->startSample = timing->endSample - static_cast<std::uint64_t>(windowSize_ - 1);
            timing->centerSample = timing->startSample + static_cast<std::uint64_t>((windowSize_ - 1) / 2);
            timing->sequence = windowsEmitted_;
            timing->valid = true;
        }
        ++windowsEmitted_;
        return true;
    }
    return false;
}

bool AnalysisScheduler::copyWindow(float* destination, int capacity) const
{
    if (destination == nullptr || filled_ != windowSize_ || capacity < windowSize_)
        return false;

    // writeIndex_ always points to the oldest sample once the ring is full.
    for (int i = 0; i < windowSize_; ++i)
        destination[i] = ring_[(writeIndex_ + i) % windowSize_];

    return true;
}

void AnalysisScheduler::reset()
{
    writeIndex_ = 0;
    filled_ = 0;
    samplesSinceWindow_ = 0;
    totalSamplesPushed_ = 0;
    windowsEmitted_ = 0;
}

} // namespace tunex
