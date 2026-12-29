#pragma once

#include <cstdint>

namespace tunex
{

// Fixed-capacity mono analysis window scheduler.
// push() is called once per audio sample. It reports the first complete window,
// then one new window every hopSize samples. copyWindow() returns samples in
// chronological order and performs no allocation.
class AnalysisScheduler
{
public:
    struct WindowTiming
    {
        std::uint64_t startSample = 0;
        std::uint64_t centerSample = 0;
        std::uint64_t endSample = 0;
        std::uint64_t sequence = 0;
        bool valid = false;
    };

    static constexpr int kMaxWindowSize = 4096;
    static constexpr int kDefaultWindowSize = 2048;
    static constexpr int kDefaultHopSize = 512;

    explicit AnalysisScheduler(int windowSize = kDefaultWindowSize,
                               int hopSize = kDefaultHopSize);

    bool push(float sample);
    // On each emitted window, reports its absolute sample interval and center.
    // Sample indices are zero-based and monotonic until reset().
    bool push(float sample, WindowTiming* timing);
    bool copyWindow(float* destination, int capacity) const;
    void reset();

    int windowSize() const { return windowSize_; }
    int hopSize() const { return hopSize_; }
    bool ready() const { return filled_ == windowSize_; }

private:
    float ring_[kMaxWindowSize] = {};
    int windowSize_ = kDefaultWindowSize;
    int hopSize_ = kDefaultHopSize;
    int writeIndex_ = 0;
    int filled_ = 0;
    int samplesSinceWindow_ = 0;
    std::uint64_t totalSamplesPushed_ = 0;
    std::uint64_t windowsEmitted_ = 0;
};

} // namespace tunex
