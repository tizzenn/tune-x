#include "PitchCorrectionController.h"

namespace tunex
{

PitchCorrectionController::Output PitchCorrectionController::process(
    float detectedFrequencyHz,
    const Settings& settings)
{
    Output output;
    output.detectedFrequencyHz = detectedFrequencyHz;

    const auto correction = engine_.process(
        detectedFrequencyHz,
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
        return output;

    const auto ratio = ratioMapper_.fromCorrectionCents(
        correction.correctionCents);
    if (!ratio.valid)
        return output;

    output.targetFrequencyHz = correction.targetFrequencyHz;
    output.correctionCents = correction.correctionCents;
    output.pitchRatio = ratio.ratio;
    output.ratioClamped = ratio.clamped;
    output.valid = true;
    return output;
}

void PitchCorrectionController::reset()
{
    engine_.reset();
}

} // namespace tunex
