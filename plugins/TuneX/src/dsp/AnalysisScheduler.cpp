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
    ring_[writeIndex_] = sample;
    writeIndex_ = (writeIndex_ + 1) % windowSize_;

    if (filled_ < windowSize_)
    {
        ++filled_;
        if (filled_ == windowSize_)
        {
            samplesSinceWindow_ = 0;
            return true;
        }
        return false;
    }

    ++samplesSinceWindow_;
    if (samplesSinceWindow_ >= hopSize_)
    {
        samplesSinceWindow_ = 0;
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
}

} // namespace tunex
