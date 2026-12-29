#pragma once

namespace tunex
{

// Fixed-capacity YIN estimator. The caller supplies a window of audio samples.
// estimate() performs no allocation. It uses low-pass decimation when the
// requested pitch range permits it to reduce work on the MPC ARM32 target.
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
        int decimationFactor = 1;
        int analysisSampleCount = 0;
        bool voiced = false;
    };

    Result estimate(const float* samples,
                    int sampleCount,
                    float sampleRate,
                    float minFrequency,
                    float maxFrequency,
                    float threshold = kDefaultThreshold) const;

private:
    mutable float decimated_[kMaxWindowSize / 2] = {};
    mutable float difference_[kMaxWindowSize / 2 + 1] = {};
    mutable float cumulativeMean_[kMaxWindowSize / 2 + 1] = {};
};

} // namespace tunex
