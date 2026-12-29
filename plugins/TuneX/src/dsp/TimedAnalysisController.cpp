#include "TimedAnalysisController.h"

#include <cmath>

namespace tunex
{

bool TimedAnalysisController::process(
    const YinDetector::Result& pitch,
    const AnalysisScheduler::WindowTiming& timing,
    const CorrectionFeatureExtractor::Features& before,
    const CorrectionFeatureExtractor::Features& after,
    float frameDurationMs,
    const CorrectionRegionDetector::Settings& settings,
    Output& output)
{
    output = Output{};
    if (!timing.valid || !std::isfinite(frameDurationMs) || frameDurationMs <= 0.0f ||
        !std::isfinite(pitch.frequencyHz) || !std::isfinite(pitch.confidence) ||
        !std::isfinite(pitch.periodicity))
    {
        reset();
        return false;
    }

    CorrectionFeatureExtractor::Features aligned;
    if (!aligner_.align(before, after, timing.centerSample, aligned))
    {
        reset();
        return false;
    }

    output.analysis.voiced = pitch.voiced;
    output.analysis.pitchConfidence = pitch.confidence;
    output.analysis.highFrequencyRatio = aligned.highFrequencyRatio;
    output.analysis.transientStrength = aligned.transientStrength;
    output.regionWet = regionDetector_.process(output.analysis, frameDurationMs, settings);
    output.sample = timing.centerSample;
    output.valid = true;
    return true;
}

void TimedAnalysisController::reset()
{
    regionDetector_.reset();
}

} // namespace tunex
