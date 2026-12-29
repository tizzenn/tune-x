#pragma once

#include <cstdint>

namespace tunex
{

// Extracts inexpensive spectral and attack features from NEW, non-overlapping
// audio hops. Feed these values to CorrectionRegionDetector alongside YIN.
// Fixed state only; no allocation or unbounded work.
class CorrectionFeatureExtractor
{
public:
    struct Features
    {
        float rms = 0.0f;
        float highFrequencyRatio = 0.0f;
        float transientStrength = 0.0f;
        std::uint64_t startSample = 0;
        std::uint64_t centerSample = 0;
        std::uint64_t endSample = 0;
        bool timingValid = false;
    };

    struct Settings
    {
        float highPassCutoffHz = 1800.0f;
        float envelopeTimeMs = 80.0f;
        float transientThreshold = 1.25f;
        float transientRange = 2.0f;
    };

    Features processHop(const float* samples, int sampleCount,
                        float sampleRate, const Settings& settings);
    // Same feature calculation, annotated with the absolute sample interval
    // represented by this non-overlapping hop.
    Features processHopAt(const float* samples, int sampleCount,
                          float sampleRate, const Settings& settings,
                          std::uint64_t firstSampleIndex);
    void reset();

private:
    float lowPassState_ = 0.0f;
    float rmsEnvelope_ = 0.0f;
    bool initialized_ = false;
};

} // namespace tunex
