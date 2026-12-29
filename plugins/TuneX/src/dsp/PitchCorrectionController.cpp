#include "PitchCorrectionController.h"

#include <cmath>

namespace tunex
{

PitchCorrectionController::Output PitchCorrectionController::process(
    float detectedFrequencyHz,
    const Settings& settings)
{
    Output output;
    output.detectedFrequencyHz = detectedFrequencyHz;

    if (!std::isfinite(detectedFrequencyHz) ||
        !std::isfinite(settings.pitchConfidence) ||
        !std::isfinite(settings.frameDurationMs) ||
        detectedFrequencyHz <= 0.0f || settings.pitchConfidence < 0.0f ||
        settings.pitchConfidence > 1.0f || settings.frameDurationMs <= 0.0f)
    {
        reset();
        return output;
    }

    const auto tracked = tracker_.process(
        detectedFrequencyHz, settings.pitchConfidence, true,
        settings.frameDurationMs);
    if (!tracked.voiced || tracked.frequencyHz <= 0.0f)
    {
        reset();
        return output;
    }

    const auto correction = engine_.process(
        tracked.frequencyHz,
        settings.keyRoot,
        settings.scale,
        settings.strengthPercent,
        settings.speedPercent,
        settings.mode,
        settings.frameDurationMs,
        settings.referenceHz,
        settings.fineTuneCents,
        settings.customMask);

    if (!correction.valid)
    {
        reset();
        return output;
    }

    const auto ratio = ratioMapper_.fromCorrectionCents(
        correction.correctionCents);
    if (!ratio.valid)
    {
        reset();
        return output;
    }

    output.trackedFrequencyHz = tracked.frequencyHz;
    output.targetFrequencyHz = correction.targetFrequencyHz;
    output.correctionCents = correction.correctionCents;
    output.pitchRatio = ratio.ratio;
    output.ratioClamped = ratio.clamped;
    output.valid = true;
    return output;
}

void PitchCorrectionController::reset()
{
    tracker_.reset();
    engine_.reset();
}

} // namespace tunex
