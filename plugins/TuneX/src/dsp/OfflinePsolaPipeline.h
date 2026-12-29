#pragma once

#include "PitchMarkGenerator.h"
#include "TdPsolaPrototype.h"

namespace tunex
{

// Offline experimental chain: supplied F0 -> waveform landmarks -> TD-PSOLA.
// Not real-time safe by latency design and not connected to the MPC callback.
class OfflinePsolaPipeline
{
public:
    struct Result
    {
        bool valid = false;
        int markCount = 0;
        int renderedGrains = 0;
        float landmarkStrength = 0.0f;
    };

    Result process(const float* input,
                   int frameCount,
                   float sampleRate,
                   float expectedFrequencyHz,
                   float pitchRatio,
                   float* output);

private:
    PitchMarkGenerator markGenerator_;
    TdPsolaPrototype renderer_;
    int marks_[PitchMarkGenerator::MaxMarks]{};
};

} // namespace tunex
