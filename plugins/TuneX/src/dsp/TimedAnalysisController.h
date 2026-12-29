#pragma once

#include "CorrectionFeatureExtractor.h"
#include "CorrectionRegionDetector.h"
#include "TimedFeatureAligner.h"
#include "YinDetector.h"
#include "AnalysisScheduler.h"

namespace tunex
{

// Joins pitch and hop-feature analysis at the pitch window's temporal center,
// then produces the wet-region control. This is analysis-side glue only: it
// does not run in, or depend on, the MPC audio callback.
class TimedAnalysisController
{
public:
    struct Output
    {
        CorrectionRegionDetector::Analysis analysis{};
        float regionWet = 0.0f;
        std::uint64_t sample = 0;
        bool valid = false;
    };

    bool process(const YinDetector::Result& pitch,
                 const AnalysisScheduler::WindowTiming& timing,
                 const CorrectionFeatureExtractor::Features& before,
                 const CorrectionFeatureExtractor::Features& after,
                 float frameDurationMs,
                 const CorrectionRegionDetector::Settings& settings,
                 Output& output);

    void reset();

private:
    TimedFeatureAligner aligner_;
    CorrectionRegionDetector regionDetector_;
};

} // namespace tunex
