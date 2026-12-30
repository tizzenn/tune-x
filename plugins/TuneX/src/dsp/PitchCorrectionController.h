#pragma once

#include "NoteTracker.h"
#include "PitchCorrectionEngine.h"
#include "PitchRatioMapper.h"
#include "VibratoDetector.h"

namespace tunex
{

// Frame-rate controller that stabilizes detected F0, quantizes it to the
// selected scale, and converts the smoothed cents correction into PSOLA ratio.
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
        float pitchConfidence = 1.0f;
        float humanizePercent = 0.0f;
        float trackingPercent = 50.0f;
        float vibratoPercent = 50.0f;
        float referenceHz = 440.0f;
        float fineTuneCents = 0.0f;
        unsigned short customMask = 0x0FFF;
    };

    struct Output
    {
        float detectedFrequencyHz = 0.0f;
        float trackedFrequencyHz = 0.0f;
        float targetFrequencyHz = 0.0f;
        float correctionCents = 0.0f;
        float residualPitchCents = 0.0f;
        float pitchRatio = 1.0f;
        bool valid = false;
        bool ratioClamped = false;
    };

    Output process(float detectedFrequencyHz, const Settings& settings);
    void reset();

private:
    NoteTracker tracker_;
    VibratoDetector vibratoDetector_;
    PitchCorrectionEngine engine_;
    PitchRatioMapper ratioMapper_;
};

} // namespace tunex
