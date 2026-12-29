#pragma once

#include <cstdint>

namespace tunex
{

class PsolaAudioHistory;

// Builds one windowed PSOLA grain from retained source audio. The output
// arrays contain sample*window and window weights for a later overlap-add.
class PsolaGrainGenerator
{
public:
    struct Result
    {
        bool valid = false;
        int sampleCount = 0;
        int halfWidth = 0;
        float sourcePeriodSamples = 0.0f;
        float synthesisPeriodSamples = 0.0f;
    };

    Result generate(const PsolaAudioHistory& history,
                    std::uint64_t sourceCenter,
                    float sourcePeriodSamples,
                    float pitchRatio,
                    float* weightedSamples,
                    float* windowWeights,
                    int capacity) const;
};

} // namespace tunex
