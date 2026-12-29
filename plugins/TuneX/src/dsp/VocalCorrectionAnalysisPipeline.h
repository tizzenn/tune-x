#pragma once

#include "PitchRatioTimeline.h"
#include "TimedPitchMarkPipeline.h"
#include "VocalCorrectionFrameController.h"

namespace tunex
{

// Analysis-side end-to-end coordinator. It creates waveform landmarks from
// timed F0 windows, computes synchronized pitch/region controls, and stores
// controls on an absolute-sample timeline for the later audio renderer.
class VocalCorrectionAnalysisPipeline
{
public:
    struct Output
    {
        bool valid = false;
        bool requiresRendererReset = false;
        bool controlPushed = false;
        int markCount = 0;
        float pitchRatio = 1.0f;
        float regionWet = 0.0f;
        std::uint64_t controlSample = 0;
        float periodSamples = 0.0f;
        float landmarkStrength = 0.0f;
    };

    bool configure(std::uint64_t* controlSamples,
                   float* controlRatios,
                   float* controlWet,
                   int controlCapacity,
                   float minimumPitchConfidence = 0.62f,
                   float minimumLandmarkStrength = 0.20f,
                   float maximumGapPeriods = 2.5f);

    Output process(const float* analysisWindow,
                   int windowSize,
                   float sampleRate,
                   const YinDetector::Result& pitch,
                   const AnalysisScheduler::WindowTiming& timing,
                   const CorrectionFeatureExtractor::Features& before,
                   const CorrectionFeatureExtractor::Features& after,
                   float frameDurationMs,
                   const CorrectionRegionDetector::Settings& regionSettings,
                   const PitchCorrectionController::Settings& pitchSettings,
                   std::uint64_t* outputMarks,
                   int markCapacity);

    void reset();
    const PitchRatioTimeline& timeline() const { return timeline_; }

private:
    VocalCorrectionFrameController frameController_;
    TimedPitchMarkPipeline markPipeline_;
    PitchRatioTimeline timeline_;
    bool configured_ = false;
};

} // namespace tunex
