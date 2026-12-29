#include "../src/dsp/VocalCorrectionFrameController.h"

#include <cmath>
#include <cstdio>

int main()
{
    int failures = 0;
    const auto check = [&failures](bool ok, const char* label)
    {
        std::printf("%s %s\n", ok ? "PASS" : "FAIL", label);
        if (!ok) ++failures;
    };

    tunex::VocalCorrectionFrameController controller;
    tunex::CorrectionRegionDetector::Settings regionSettings;
    tunex::PitchCorrectionController::Settings pitchSettings;
    pitchSettings.keyRoot = 0;
    pitchSettings.scale = tunex::ScaleType::Major;
    pitchSettings.strengthPercent = 100.0f;
    pitchSettings.speedPercent = 100.0f;
    pitchSettings.mode = tunex::CorrectionMode::HardTune;
    pitchSettings.frameDurationMs = 10.0f;

    tunex::AnalysisScheduler::WindowTiming timing;
    timing.startSample = 0;
    timing.centerSample = 1023;
    timing.endSample = 2047;
    timing.valid = true;

    tunex::CorrectionFeatureExtractor::Features before;
    before.rms = 0.2f;
    before.highFrequencyRatio = 0.1f;
    before.transientStrength = 0.05f;
    before.centerSample = 767;
    before.timingValid = true;
    auto after = before;
    after.centerSample = 1279;

    tunex::YinDetector::Result pitch;
    pitch.frequencyHz = 210.0f;
    pitch.confidence = 0.98f;
    pitch.periodicity = 0.98f;
    pitch.voiced = true;

    tunex::VocalCorrectionFrameController::Output output;
    bool ok = false;
    for (int i = 0; i < 40; ++i)
        ok = controller.process(pitch, timing, before, after, 10.0f,
                                regionSettings, pitchSettings, output);
    check(ok && output.valid && output.pitchValid &&
              output.sample == timing.centerSample,
          "produces synchronized pitch and region controls");
    check(output.pitchRatio > 1.0f && output.regionWet > 0.0f,
          "voiced in-range material receives pitch correction and wet permission");

    pitch.voiced = false;
    ok = controller.process(pitch, timing, before, after, 10.0f,
                            regionSettings, pitchSettings, output);
    check(ok && output.valid && !output.pitchValid &&
              output.pitchRatio == 1.0f && output.regionWet < 0.1f,
          "unvoiced material is unity pitch and dry");

    pitch.voiced = true;
    pitch.confidence = 0.2f;
    ok = controller.process(pitch, timing, before, after, 10.0f,
                            regionSettings, pitchSettings, output);
    check(ok && !output.pitchValid && output.regionWet < 0.1f,
          "low-confidence pitch cannot drive either correction or wet mix");

    pitch.confidence = 0.98f;
    before.highFrequencyRatio = 0.98f;
    after.highFrequencyRatio = 0.98f;
    ok = controller.process(pitch, timing, before, after, 10.0f,
                            regionSettings, pitchSettings, output);
    check(ok && output.regionWet < 0.20f,
          "consonant protection rapidly reduces wet permission");

    controller.reset();
    timing.valid = true;
    pitch.voiced = true;
    pitch.confidence = 0.98f;
    before.highFrequencyRatio = 0.1f;
    after.highFrequencyRatio = 0.1f;
    before.transientStrength = 0.05f;
    after.transientStrength = 0.05f;
    pitchSettings.mode = tunex::CorrectionMode::Musical;
    pitchSettings.speedPercent = 0.0f;
    pitchSettings.frameDurationMs = 1.0f;
    ok = controller.process(pitch, timing, before, after, 10.0f,
                            regionSettings, pitchSettings, output);
    check(ok && output.pitchValid &&
              output.pitch.correctionCents > 2.5f &&
              output.pitch.correctionCents < 5.0f,
          "uses actual analysis-frame duration for pitch smoothing");

    timing.valid = false;
    ok = controller.process(pitch, timing, before, after, 10.0f,
                            regionSettings, pitchSettings, output);
    check(!ok && !output.valid && output.pitchRatio == 1.0f &&
              output.regionWet == 0.0f,
          "invalid timing clears state and returns safe dry unity controls");

    std::printf("\n%d failure(s)\n", failures);
    return failures == 0 ? 0 : 1;
}
