#pragma once

#include "PitchMarkGenerator.h"

#include <cstdint>

namespace tunex
{

// Converts F0-guided local waveform landmarks into absolute sample positions.
class TimedPitchMarkAnalyzer
{
public:
    struct Result
    {
        bool valid = false;
        int markCount = 0;
        float periodSamples = 0.0f;
        float landmarkStrength = 0.0f;
    };

    Result analyze(const float* input, int frameCount, float sampleRate,
                   float expectedFrequencyHz, std::uint64_t windowStartSample,
                   std::uint64_t* absoluteMarks, int markCapacity) const;

private:
    mutable int localMarks_[PitchMarkGenerator::MaxMarks]{};
    PitchMarkGenerator generator_;
};

} // namespace tunex
