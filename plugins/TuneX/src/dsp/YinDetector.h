#pragma once

namespace tunex
{

// Fixed-capacity YIN estimator. The caller supplies a window of audio samples.
// estimate() performs no allocation and is suitable for a preallocated DSP path.
// This first implementation is a detector prototype; frame scheduling and CPU
// budgeting will be integrated and measured separately.
class YinDetector
{
public:
    static constexpr int kMaxWindowSize = 4096;
    static constexpr float kDefaultThreshold = 0.15f;

    struct Result
    {
        float frequencyHz = 0.0f;
        float confidence = 0.0f;
        float periodicity = 0.0f;
        bool voiced = false;
    };

    Result estimate(const float* samples,
                    int sampleCount,
                    float sampleRate,
                    float minFrequency,
                    float maxFrequency,
                    float threshold = kDefaultThreshold) const;

private:
    mutable float difference_[kMaxWindowSize / 2 + 1] = {};
    mutable float cumulativeMean_[kMaxWindowSize / 2 + 1] = {};
};

} // namespace tunex
