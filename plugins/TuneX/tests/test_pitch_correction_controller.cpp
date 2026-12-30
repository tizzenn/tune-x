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
    check(jumpA.valid && jumpA.trackedFrequencyHz < 220.0f &&
              jumpB.valid && jumpB.trackedFrequencyHz > 430.0f &&
              jumpB.targetFrequencyHz > 430.0f,
          "accepts a large pitch transition after the configured elapsed confirmation time");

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

    tunex::PitchCorrectionController noVibratoController;
    tunex::PitchCorrectionController vibratoAwareController;
    settings.scale = tunex::ScaleType::Major;
    settings.strengthPercent = 100.0f;
    settings.speedPercent = 100.0f;
    settings.humanizePercent = 0.0f;
    settings.vibratoPercent = 0.0f;
    settings.frameDurationMs = 5.0f;
    noVibratoController.process(220.0f, settings);
    settings.vibratoPercent = 100.0f;
    vibratoAwareController.process(220.0f, settings);
    double plainCorrectionEnergy = 0.0;
    double vibratoPreservedCorrectionEnergy = 0.0;
    for (int i = 0; i < 260; ++i)
    {
        const float cents = 18.0f * std::sin(
            2.0f * 3.14159265358979323846f * 5.0f *
            static_cast<float>(i) * 0.005f);
        const float inputHz = 220.0f * std::exp2(cents / 1200.0f);
        settings.vibratoPercent = 0.0f;
        const auto plain = noVibratoController.process(inputHz, settings);
        settings.vibratoPercent = 100.0f;
        const auto aware = vibratoAwareController.process(inputHz, settings);
        if (i > 220)
        {
            plainCorrectionEnergy += plain.correctionCents * plain.correctionCents;
            vibratoPreservedCorrectionEnergy +=
                aware.correctionCents * aware.correctionCents;
        }
    }
    std::printf("Vibrato correction energy: plain=%.3f preserved=%.3f ratio=%.3f\\n",
                plainCorrectionEnergy, vibratoPreservedCorrectionEnergy,
                vibratoPreservedCorrectionEnergy / plainCorrectionEnergy);
    check(vibratoPreservedCorrectionEnergy < plainCorrectionEnergy * 0.98,
          "Vibrato control preserves periodic modulation independently of Humanize");

    tunex::PitchCorrectionController noAliasController;
    tunex::PitchCorrectionController aliasGuardController;
    settings.vibratoPercent = 0.0f;
    noAliasController.process(220.0f, settings);
    settings.vibratoPercent = 100.0f;
    aliasGuardController.process(220.0f, settings);
    double noAliasEnergy = 0.0;
    double aliasGuardEnergy = 0.0;
    for (int i = 0; i < 260; ++i)
    {
        const float cents = 16.0f * std::sin(
            2.0f * 3.14159265358979323846f * 10.0f *
            static_cast<float>(i) * 0.005f);
        const float inputHz = 220.0f * std::exp2(cents / 1200.0f);
        settings.vibratoPercent = 0.0f;
        const auto plain = noAliasController.process(inputHz, settings);
        settings.vibratoPercent = 100.0f;
        const auto guarded = aliasGuardController.process(inputHz, settings);
        if (i > 220)
        {
            noAliasEnergy += plain.correctionCents * plain.correctionCents;
            aliasGuardEnergy += guarded.correctionCents * guarded.correctionCents;
        }
    }
    const double aliasEnergyRatio = aliasGuardEnergy / noAliasEnergy;
    std::printf("10 Hz alias-guard correction energy ratio: %.3f\n",
                aliasEnergyRatio);
    check(aliasEnergyRatio > 0.98 && aliasEnergyRatio < 1.02,
          "Vibrato control does not preserve a false 5 Hz subharmonic from 10 Hz modulation");

    std::printf("\n%d failure(s)\n", failures);
    return failures == 0 ? 0 : 1;
}
