#include "VocalCorrectionAnalysisPipeline.h"

#include <cmath>

namespace tunex
{

bool VocalCorrectionAnalysisPipeline::configure(
    std::uint64_t* controlSamples,
    float* controlRatios,
    float* controlWet,
    int controlCapacity,
    float minimumPitchConfidence,
    float minimumLandmarkStrength,
    float maximumGapPeriods)
{
    configured_ = false;
    if (!timeline_.configure(controlSamples, controlRatios, controlWet,
                             controlCapacity) ||
        !markPipeline_.configure(minimumPitchConfidence,
                                 minimumLandmarkStrength,
                                 maximumGapPeriods))
        return false;
    frameController_.reset();
    configured_ = true;
    return true;
}

VocalCorrectionAnalysisPipeline::Output
VocalCorrectionAnalysisPipeline::process(
    const float* analysisWindow,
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
    int markCapacity)
{
    Output output;
    if (!configured_ || !analysisWindow || !outputMarks || markCapacity < 1)
        return output;

    VocalCorrectionFrameController::Output frame;
    if (!frameController_.process(
            pitch, timing, before, after, frameDurationMs,
            regionSettings, pitchSettings, frame))
    {
        reset();
        return output;
    }

    output.valid = true;
    output.pitchRatio = frame.pitchValid ? frame.pitchRatio : 1.0f;
    output.regionWet = frame.regionWet;
    output.controlSample = frame.sample;

    const auto marks = markPipeline_.process(
        analysisWindow, windowSize, sampleRate, pitch, timing,
        outputMarks, markCapacity);
    if (!marks.valid)
    {
        reset();
        output.valid = false;
        return output;
    }

    output.requiresRendererReset = marks.requiresRendererReset;
    output.markCount = marks.markCount;
    output.periodSamples = marks.periodSamples;
    output.landmarkStrength = marks.landmarkStrength;

    // Unvoiced or low-confidence frames must never leave a non-unity ratio
    // associated with a dry-only region.
    if (!frame.pitchValid || marks.requiresRendererReset)
    {
        output.pitchRatio = 1.0f;
        output.regionWet = 0.0f;
    }

    if (!timeline_.push(output.controlSample, output.pitchRatio,
                        output.regionWet))
    {
        reset();
        output.valid = false;
        output.markCount = 0;
        output.pitchRatio = 1.0f;
        output.regionWet = 0.0f;
        return output;
    }

    output.controlPushed = true;
    return output;
}

void VocalCorrectionAnalysisPipeline::reset()
{
    frameController_.reset();
    markPipeline_.reset();
    timeline_.reset();
}

} // namespace tunex
