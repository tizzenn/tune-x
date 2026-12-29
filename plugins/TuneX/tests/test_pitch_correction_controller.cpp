#include "../src/dsp/PitchCorrectionController.h"

#include <cmath>
#include <cstdio>

int main()
{
    int failures = 0;
    const auto check = [&failures](bool ok, const char* name)
    {
        std::printf("%s %s\n", ok ? "PASS" : "FAIL", name);
        if (!ok) ++failures;
    };

    tunex::PitchCorrectionController controller;
    tunex::PitchCorrectionController::Settings settings;
    settings.keyRoot = 0;
    settings.scale = tunex::ScaleType::Major;
    settings.strengthPercent = 100.0f;
    settings.speedPercent = 100.0f;
    settings.mode = tunex::CorrectionMode::HardTune;
    settings.frameDurationMs = 20.0f;

    auto output = controller.process(210.0f, settings);
    check(output.valid && output.targetFrequencyHz > 219.0f &&
              output.targetFrequencyHz < 221.0f,
          "quantizes a G-sharp input to the upper A note in C major");
    check(output.correctionCents > 70.0f && output.correctionCents < 90.0f,
          "reports positive correction cents for a flat input");
    check(output.pitchRatio > 1.04f && output.pitchRatio < 1.06f,
          "converts positive cents to a pitch-raising ratio");

    controller.reset();
    settings.scale = tunex::ScaleType::Chromatic;
    output = controller.process(220.0f, settings);
    check(output.valid && std::fabs(output.pitchRatio - 1.0f) < 1.0e-5f,
          "leaves an in-tune chromatic input at unity ratio");

    controller.reset();
    settings.strengthPercent = 0.0f;
    output = controller.process(210.0f, settings);
    check(output.valid && std::fabs(output.pitchRatio - 1.0f) < 1.0e-5f,
          "zero Strength disables pitch-ratio correction");

    controller.reset();
    output = controller.process(0.0f, settings);
    check(!output.valid && output.pitchRatio == 1.0f,
          "invalid F0 fails safely to unity ratio");

    controller.reset();
    settings.scale = tunex::ScaleType::Major;
    settings.strengthPercent = 100.0f;
    settings.pitchConfidence = 0.98f;
    output = controller.process(210.0f, settings);
    check(output.valid && output.trackedFrequencyHz > 205.0f &&
              output.trackedFrequencyHz < 215.0f,
          "initial voiced frame seeds the stabilized F0");

    auto jumpA = controller.process(440.0f, settings);
    auto jumpB = controller.process(440.0f, settings);
    auto jumpC = controller.process(440.0f, settings);
    check(jumpA.valid && jumpB.valid &&
              jumpA.trackedFrequencyHz < 220.0f &&
              jumpB.trackedFrequencyHz < 220.0f &&
              jumpC.valid && jumpC.trackedFrequencyHz > 430.0f &&
              jumpC.targetFrequencyHz > 430.0f,
          "requires three agreeing frames before accepting a large pitch jump");

    controller.reset();
    settings.pitchConfidence = 0.2f;
    output = controller.process(440.0f, settings);
    check(!output.valid && output.pitchRatio == 1.0f,
          "low YIN confidence cannot initialize the pitch tracker");

    controller.reset();
    settings.pitchConfidence = 0.98f;
    settings.strengthPercent = 100.0f;
    settings.humanizePercent = 0.0f;
    controller.process(210.0f, settings);
    const auto fullyCorrected = controller.process(212.0f, settings);

    controller.reset();
    settings.humanizePercent = 100.0f;
    controller.process(210.0f, settings);
    const auto naturalMovement = controller.process(212.0f, settings);
    check(fullyCorrected.valid && naturalMovement.valid &&
              naturalMovement.residualPitchCents > 1.0f &&
              naturalMovement.correctionCents >
                  fullyCorrected.correctionCents + 1.0f,
          "Humanize retains fast pitch movement instead of correcting all vibrato");

    controller.reset();
    settings.humanizePercent = 0.0f;
    settings.strengthPercent = 0.0f;
    controller.process(210.0f, settings);
    output = controller.process(212.0f, settings);
    check(output.valid && std::fabs(output.pitchRatio - 1.0f) < 1.0e-5f,
          "Humanize cannot override zero Strength");

    tunex::PitchCorrectionController naturalController;
    tunex::PitchCorrectionController fullHumanizeController;
    settings.scale = tunex::ScaleType::Major;
    settings.strengthPercent = 100.0f;
    settings.frameDurationMs = 1.0f;
    settings.humanizePercent = 0.0f;
    naturalController.process(210.0f, settings);
    const auto reducedVibrato = naturalController.process(215.0f, settings);

    settings.humanizePercent = 100.0f;
    fullHumanizeController.process(210.0f, settings);
    const auto preservedVibrato = fullHumanizeController.process(215.0f, settings);
    check(reducedVibrato.valid && preservedVibrato.valid &&
              preservedVibrato.residualPitchCents > 20.0f &&
              preservedVibrato.correctionCents >
                  reducedVibrato.correctionCents + 20.0f,
          "Humanize preserves source pitch movement around the corrected note");

    std::printf("\n%d failure(s)\n", failures);    std::printf("\n%d failure(s)\n", failures);
    return failures == 0 ? 0 : 1;
}
