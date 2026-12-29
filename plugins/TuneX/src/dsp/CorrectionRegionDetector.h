#pragma once

namespace tunex
{

// Produces a smoothed wet/dry control signal for pitch correction.
// The caller supplies pitch-analysis and lightweight spectral/transient
// features; this class does not classify phonemes and performs no allocation.
class CorrectionRegionDetector
{
public:
    struct Analysis
    {
        bool voiced = false;
        float pitchConfidence = 0.0f;    // 0..1, higher is more periodic
        float highFrequencyRatio = 0.0f; // 0..1, upper-band energy ratio
        float transientStrength = 0.0f;   // 0..1, frame-to-frame attack strength
    };

    struct Settings
    {
        float minPitchConfidence = 0.62f;
        float highFrequencyStart = 0.45f;
        float transientStart = 0.55f;
        float wetAttackMs = 12.0f; // dry -> corrected
        float dryReleaseMs = 4.0f; // corrected -> dry
    };

    // Returns desired wet amount in [0, 1]. Call once per analysis hop.
    float process(const Analysis& analysis, float frameDurationMs, const Settings& settings);
    void reset() { wetAmount_ = 0.0f; }
    float currentWetAmount() const { return wetAmount_; }

private:
    float wetAmount_ = 0.0f;
};

} // namespace tunex
