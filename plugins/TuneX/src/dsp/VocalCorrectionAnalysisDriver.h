#pragma once

#include "AnalysisScheduler.h"
#include "CorrectionFeatureExtractor.h"
#include "PitchRatioTimeline.h"
#include "VocalCorrectionAnalysisPipeline.h"
#include "YinDetector.h"

namespace tunex
{

// Drives the complete analysis path from contiguous mono input blocks.
// It owns only fixed-size DSP state; control history and emitted mark storage
// are supplied by the caller.
class VocalCorrectionAnalysisDriver
{
public:
    static constexpr int FeatureHistorySize = 8;
    static constexpr int MaxOutputMarks = PitchMarkGenerator::MaxMarks;

    struct Settings
    {
        float minFrequencyHz = 60.0f;
        float maxFrequencyHz = 1200.0f;
        float detectionPercent = 50.0f;
        CorrectionFeatureExtractor::Settings features{};
        CorrectionRegionDetector::Settings region{};
        PitchCorrectionController::Settings pitch{};
    };

    struct Output
    {
        bool valid = false;
        bool requiresRendererReset = false;
        bool markOverflow = false;
        int analysisFrames = 0;
        int markCount = 0;
        std::uint64_t nextInputSample = 0;
    };

    bool configure(std::uint64_t* controlSamples,
                   float* controlRatios,
                   float* controlWet,
                   int controlCapacity,
                   const Settings& settings);

    bool reset(std::uint64_t firstInputSample);

    Output processBlock(const float* monoInput,
                        int sampleCount,
                        std::uint64_t firstInputSample,
                        float sampleRate,
                        const Settings& settings,
                        std::uint64_t* outputMarks,
                        int outputMarkCapacity);

    const PitchRatioTimeline& timeline() const { return pipeline_.timeline(); }

private:
    bool findFeatureBracket(std::uint64_t centerSample,
                            CorrectionFeatureExtractor::Features& before,
                            CorrectionFeatureExtractor::Features& after) const;
    void pushFeature(const CorrectionFeatureExtractor::Features& feature);

    AnalysisScheduler scheduler_;
    YinDetector yin_;
    CorrectionFeatureExtractor featureExtractor_;
    VocalCorrectionAnalysisPipeline pipeline_;

    float analysisWindow_[AnalysisScheduler::kMaxWindowSize]{};
    float featureHop_[AnalysisScheduler::kDefaultHopSize]{};
    int featureHopFill_ = 0;
    std::uint64_t featureHopStartSample_ = 0;

    CorrectionFeatureExtractor::Features featureHistory_[FeatureHistorySize]{};
    int featureHistoryStart_ = 0;
    int featureHistoryCount_ = 0;

    std::uint64_t markScratch_[MaxOutputMarks]{};
    std::uint64_t expectedInputSample_ = 0;
    std::uint64_t streamStartSample_ = 0;
    float activeSampleRate_ = 0.0f;
    bool configured_ = false;
    bool initialized_ = false;
};

} // namespace tunex
