#pragma once

#include "CorrectionSmoother.h"
#include "ScaleQuantizer.h"

namespace tunex
{

enum class CorrectionMode
{
    Musical = 0,
    Melodic,
    HardTune
};

class PitchCorrectionEngine
{
public:
    struct Result
    {
        float targetFrequencyHz = 0.0f;
        float correctionCents = 0.0f;
        float unsmoothedCorrectionCents = 0.0f;
        float timeConstantMs = 0.0f;
        bool valid = false;
    };

    // Processes one voiced analysis frame. Positive correctionCents means
    // the pitch shifter must raise the input; negative means lower it.
    Result process(float inputFrequencyHz,
                   int keyRoot,
                   ScaleType scale,
                   float strengthPercent,
                   float speedPercent,
                   CorrectionMode mode,
                   float frameDurationMs,
                   float referenceHz = 440.0f,
                   float fineTuneCents = 0.0f,
                   unsigned short customMask = 0x0FFF);

    void reset();
    static float timeConstantForSpeed(float speedPercent, CorrectionMode mode);

private:
    ScaleQuantizer quantizer_;
    CorrectionSmoother smoother_;
};

} // namespace tunex
