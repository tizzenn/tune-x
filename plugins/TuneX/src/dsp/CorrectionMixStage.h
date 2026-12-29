#pragma once

namespace tunex
{

// Final insert-stage blend. Combines the user's global Mix control with the
// per-hop or per-sample consonant/transient protection amount, then smooths
// it per sample. Buffers are caller-owned; processing performs no allocation.
class CorrectionMixStage
{
public:
    struct Settings
    {
        float userMix = 1.0f;       // 0..1, front-panel Mix knob
        float outputGain = 1.0f;    // linear gain; unity is the default
        float smoothingMs = 5.0f;
        bool bypass = false;
    };

    void process(const float* dry, const float* corrected, float* output,
                 int sampleCount, float sampleRate, float regionWet,
                 const Settings& settings);

    // Per-sample region envelope, typically queried from PitchRatioTimeline
    // at each output sample. Allows consonant protection to move within a
    // host block without reducing it to one scalar value.
    void processWithWetEnvelope(const float* dry,
                                const float* corrected,
                                float* output,
                                int sampleCount,
                                float sampleRate,
                                const float* regionWet,
                                const Settings& settings);

    void reset(float wetAmount = 0.0f);
    float currentWetAmount() const { return wetAmount_; }

private:
    float wetAmount_ = 0.0f;
};

} // namespace tunex
