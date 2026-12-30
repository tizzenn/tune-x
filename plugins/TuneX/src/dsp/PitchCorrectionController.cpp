#include "PitchCorrectionController.h"

#include <algorithm>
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
        !std::isfinite(settings.humanizePercent) ||
        !std::isfinite(settings.vibratoPercent) ||
        !std::isfinite(settings.frameDurationMs) ||
        detectedFrequencyHz <= 0.0f || settings.pitchConfidence < 0.0f ||
        settings.pitchConfidence > 1.0f ||
        settings.humanizePercent < 0.0f || settings.humanizePercent > 100.0f ||
        settings.vibratoPercent < 0.0f || settings.vibratoPercent > 100.0f ||
        settings.frameDurationMs <= 0.0f)
    {
        reset();
        return output;
    }

    const auto tracked = tracker_.process(
        detectedFrequencyHz, settings.pitchConfidence, true,
        settings.frameDurationMs, settings.trackingPercent);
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

    const float residualCents = 1200.0f *
        std::log2(detectedFrequencyHz / tracked.frequencyHz);
    const float strength = std::max(0.0f,
        std::min(100.0f, settings.strengthPercent)) / 100.0f;
    const float humanize = settings.humanizePercent / 100.0f;
    const auto vibrato = vibratoDetector_.process(
        residualCents, settings.frameDurationMs);
    const float vibratoPreservation =
        (settings.vibratoPercent / 100.0f) * vibrato.confidence;
    const float preservedMovement = humanize +
        (1.0f - humanize) * vibratoPreservation;
    const float effectiveCorrection = correction.correctionCents -
        residualCents * (1.0f - preservedMovement) * strength;

    const auto ratio = ratioMapper_.fromCorrectionCents(
        effectiveCorrection);
    if (!ratio.valid)
    {
        reset();
        return output;
    }

    output.trackedFrequencyHz = tracked.frequencyHz;
    output.targetFrequencyHz = correction.targetFrequencyHz;
    output.correctionCents = effectiveCorrection;
    output.residualPitchCents = residualCents;
    output.pitchRatio = ratio.ratio;
    output.ratioClamped = ratio.clamped;
    output.valid = true;
    return output;
}

void PitchCorrectionController::reset()
{
    tracker_.reset();
    vibratoDetector_.reset();
    engine_.reset();
}

} // namespace tunex
