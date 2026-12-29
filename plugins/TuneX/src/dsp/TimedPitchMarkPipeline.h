#pragma once

#include "PitchMarkGenerator.h"
#include "PitchMarkStream.h"
#include "TimedPitchMarkAnalyzer.h"
#include "YinDetector.h"
#include "AnalysisScheduler.h"

#include <cstdint>

namespace tunex
{

// Joins a timed YIN result with F0-guided landmark generation and the
// overlap-deduplicating absolute mark stream. It runs at analysis-frame rate.
class TimedPitchMarkPipeline
{
public:
    struct Output
    {
        bool valid = false;
        bool requiresRendererReset = false;
        int markCount = 0;
        float periodSamples = 0.0f;
        float landmarkStrength = 0.0f;
        std::uint64_t lastMark = 0;
    };

    bool configure(float minimumConfidence = 0.62f,
                   float minimumLandmarkStrength = 0.20f,
                   float maximumGapPeriods = 2.5f);

    Output process(const float* window,
                   int windowSize,
                   float sampleRate,
                   const YinDetector::Result& pitch,
                   const AnalysisScheduler::WindowTiming& timing,
                   std::uint64_t* outputMarks,
                   int outputCapacity);

    void reset();

private:
    std::uint64_t absoluteScratch_[PitchMarkGenerator::MaxMarks]{};
    TimedPitchMarkAnalyzer analyzer_;
    PitchMarkStream stream_;
    float minimumConfidence_ = 0.62f;
};

} // namespace tunex
