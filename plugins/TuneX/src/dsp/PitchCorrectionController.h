#pragma once

#include "PitchCorrectionEngine.h"
#include "PitchRatioMapper.h"

namespace tunex
{

// Frame-rate controller that converts detected F0 directly into the ratio
// consumed by StreamingPsolaScheduler. Audio rendering remains elsewhere.
class PitchCorrectionController
{
public:
    struct Settings
    {
        int keyRoot = 0;
        ScaleType scale = ScaleType::Major;
        float strengthPercent = 100.0f;
        float speedPercent = 50.0f;
        CorrectionMode mode = CorrectionMode::Musical;
        float frameDurationMs = 10.0f;
        float referenceHz = 440.0f;
        float fineTuneCents = 0.0f;
        unsigned short customMask = 0x0FFF;
    };

    struct Output
    {
        float detectedFrequencyHz = 0.0f;
        float targetFrequencyHz = 0.0f;
        float correctionCents = 0.0f;
        float pitchRatio = 1.0f;
        bool valid = false;
        bool ratioClamped = false;
    };

    Output process(float detectedFrequencyHz, const Settings& settings);
    void reset();

private:
    PitchCorrectionEngine engine_;
    PitchRatioMapper ratioMapper_;
};

} // namespace tunex
