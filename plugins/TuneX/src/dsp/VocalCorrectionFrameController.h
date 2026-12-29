#pragma once

#include "PitchCorrectionController.h"
#include "TimedAnalysisController.h"

namespace tunex
{

// Produces one synchronized control frame for the PSOLA renderer and final
// dry/wet mix. Pitch ratio and consonant protection share the same sample time.
class VocalCorrectionFrameController
{
public:
    struct Output
    {
        PitchCorrectionController::Output pitch{};
        CorrectionRegionDetector::Analysis regionAnalysis{};
        float pitchRatio = 1.0f;
        float regionWet = 0.0f;
        std::uint64_t sample = 0;
        bool pitchValid = false;
        bool valid = false;
    };

    bool process(const YinDetector::Result& pitch,
                 const AnalysisScheduler::WindowTiming& timing,
                 const CorrectionFeatureExtractor::Features& before,
                 const CorrectionFeatureExtractor::Features& after,
                 float frameDurationMs,
                 const CorrectionRegionDetector::Settings& regionSettings,
                 const PitchCorrectionController::Settings& pitchSettings,
                 Output& output);

    void reset();

private:
    TimedAnalysisController analysisController_;
    PitchCorrectionController pitchController_;
};

} // namespace tunex
