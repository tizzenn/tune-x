#pragma once

namespace tunex
{

// Experimental periodic-landmark generator driven by an external F0 estimate.
// These are waveform-cycle landmarks, not guaranteed glottal epochs.
class PitchMarkGenerator
{
public:
    static constexpr int MaxFrames = 8192;
    static constexpr int MaxMarks = 1024;

    struct Result
    {
        bool valid = false;
        int markCount = 0;
        float periodSamples = 0.0f;
        float landmarkStrength = 0.0f;
    };

    // Finds a positive waveform landmark and follows it at the supplied period.
    // Caller owns mark storage. No allocation; markCapacity is always respected.
    Result generate(const float* input,
                    int frameCount,
                    float sampleRate,
                    float expectedFrequencyHz,
                    int* marks,
                    int markCapacity) const;
};

} // namespace tunex
