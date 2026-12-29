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

    auto output = controller.process(207.652f, settings);
    check(output.valid && output.targetFrequencyHz > 219.0f &&
              output.targetFrequencyHz < 221.0f,
          "quantizes a G-sharp input to the upper A note in C major");
    check(output.correctionCents > 90.0f && output.correctionCents < 110.0f,
          "reports positive correction cents for a flat input");
    check(output.pitchRatio > 1.05f && output.pitchRatio < 1.07f,
          "converts positive cents to a pitch-raising ratio");

    controller.reset();
    settings.scale = tunex::ScaleType::Chromatic;
    output = controller.process(220.0f, settings);
    check(output.valid && std::fabs(output.pitchRatio - 1.0f) < 1.0e-5f,
          "leaves an in-tune chromatic input at unity ratio");

    controller.reset();
    settings.strengthPercent = 0.0f;
    output = controller.process(207.652f, settings);
    check(output.valid && std::fabs(output.pitchRatio - 1.0f) < 1.0e-5f,
          "zero Strength disables pitch-ratio correction");

    controller.reset();
    output = controller.process(0.0f, settings);
    check(!output.valid && output.pitchRatio == 1.0f,
          "invalid F0 fails safely to unity ratio");

    std::printf("\n%d failure(s)\n", failures);
    return failures == 0 ? 0 : 1;
}
