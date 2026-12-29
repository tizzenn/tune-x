#include "VocalCorrectionFrameController.h"

#include <cmath>

namespace tunex
{

bool VocalCorrectionFrameController::process(
    const YinDetector::Result& pitch,
    const AnalysisScheduler::WindowTiming& timing,
    const CorrectionFeatureExtractor::Features& before,
    const CorrectionFeatureExtractor::Features& after,
    float frameDurationMs,
    const CorrectionRegionDetector::Settings& regionSettings,
    const PitchCorrectionController::Settings& pitchSettings,
    Output& output)
{
    output = Output{};

    TimedAnalysisController::Output analysis;
    if (!analysisController_.process(pitch, timing, before, after,
                                     frameDurationMs, regionSettings, analysis))
    {
        reset();
        return false;
    }

    output.regionAnalysis = analysis.analysis;
    output.regionWet = analysis.regionWet;
    output.sample = analysis.sample;
    output.valid = true;

    if (!pitch.voiced || !std::isfinite(pitch.frequencyHz) ||
        !std::isfinite(pitch.confidence) || pitch.frequencyHz <= 0.0f ||
        pitch.confidence < regionSettings.minPitchConfidence ||
        analysis.regionWet <= 0.0f)
    {
        pitchController_.reset();
        output.pitchRatio = 1.0f;
        return true;
    }

    auto synchronizedPitchSettings = pitchSettings;
    synchronizedPitchSettings.frameDurationMs = frameDurationMs;
    synchronizedPitchSettings.pitchConfidence = pitch.confidence;
    output.pitch = pitchController_.process(pitch.frequencyHz,
                                            synchronizedPitchSettings);
    output.pitchValid = output.pitch.valid;
    output.pitchRatio = output.pitch.valid ? output.pitch.pitchRatio : 1.0f;
    return true;
}

void VocalCorrectionFrameController::reset()
{
    analysisController_.reset();
    pitchController_.reset();
}

} // namespace tunex
