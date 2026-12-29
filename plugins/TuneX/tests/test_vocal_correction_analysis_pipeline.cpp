#include "../src/dsp/VocalCorrectionAnalysisPipeline.h"

#include <cmath>
#include <cstdio>
#include <cstdint>

namespace
{
constexpr float kPi = 3.14159265358979323846f;
constexpr float kRate = 44100.0f;
constexpr int kWindow = 2048;

void makeWindow(float* samples, std::uint64_t firstSample)
{
    for (int i = 0; i < kWindow; ++i)
    {
        const double phase = 2.0 * static_cast<double>(kPi) * 220.0 *
            static_cast<double>(firstSample + static_cast<std::uint64_t>(i)) /
            static_cast<double>(kRate);
        samples[i] = 0.65f * static_cast<float>(std::sin(phase)) +
                     0.2f * static_cast<float>(std::sin(2.0 * phase)) +
                     0.1f * static_cast<float>(std::sin(3.0 * phase));
    }
}
}

int main()
{
    int failures = 0;
    const auto check = [&failures](bool ok, const char* label)
    {
        std::printf("%s %s\n", ok ? "PASS" : "FAIL", label);
        if (!ok) ++failures;
    };

    std::uint64_t controlSamples[32]{};
    float controlRatios[32]{};
    float controlWet[32]{};
    tunex::VocalCorrectionAnalysisPipeline pipeline;
    check(pipeline.configure(controlSamples, controlRatios, controlWet, 32),
          "configures analysis pipeline with fixed caller-owned control history");

    float window[kWindow]{};
    std::uint64_t marks[tunex::PitchMarkGenerator::MaxMarks]{};
    tunex::YinDetector::Result pitch;
    pitch.frequencyHz = 220.0f;
    pitch.confidence = 0.98f;
    pitch.periodicity = 0.98f;
    pitch.voiced = true;

    tunex::CorrectionRegionDetector::Settings regionSettings;
    tunex::PitchCorrectionController::Settings pitchSettings;
    pitchSettings.keyRoot = 0;
    pitchSettings.scale = tunex::ScaleType::Major;
    pitchSettings.strengthPercent = 100.0f;
    pitchSettings.speedPercent = 100.0f;
    pitchSettings.mode = tunex::CorrectionMode::HardTune;

    tunex::CorrectionFeatureExtractor::Features before;
    before.rms = 0.2f;
    before.highFrequencyRatio = 0.1f;
    before.transientStrength = 0.05f;
    before.timingValid = true;
    auto after = before;

    tunex::VocalCorrectionAnalysisPipeline::Output output;
    for (int frame = 0; frame < 5; ++frame)
    {
        const std::uint64_t start = static_cast<std::uint64_t>(frame * 512);
        const std::uint64_t center = start + (kWindow - 1) / 2;
        makeWindow(window, start);
        tunex::AnalysisScheduler::WindowTiming timing;
        timing.startSample = start;
        timing.centerSample = center;
        timing.endSample = start + kWindow - 1;
        timing.sequence = static_cast<std::uint64_t>(frame);
        timing.valid = true;
        before.centerSample = center - 256;
        after.centerSample = center + 256;
        before.startSample = before.centerSample - 127;
        before.endSample = before.centerSample + 128;
        after.startSample = after.centerSample - 127;
        after.endSample = after.centerSample + 128;
        before.timingValid = true;
        after.timingValid = true;

        output = pipeline.process(window, kWindow, kRate, pitch, timing,
                                  before, after, 512.0f * 1000.0f / kRate,
                                  regionSettings, pitchSettings, marks,
                                  tunex::PitchMarkGenerator::MaxMarks);
    }

    check(output.valid && output.controlPushed &&
              output.controlSample == 4u * 512u + 1023u,
          "joins synchronized pitch and region controls at absolute YIN centers");
    check(pipeline.timeline().size() == 5,
          "stores every analysis control frame in the absolute timeline");
    check(output.markCount > 0 && output.periodSamples > 150.0f &&
              output.periodSamples < 250.0f,
          "generates absolute source-cycle landmarks from the same timed windows");

    tunex::PitchRatioTimeline::Control control;
    check(pipeline.timeline().query(output.controlSample, control) &&
              std::fabs(control.pitchRatio - output.pitchRatio) < 1.0e-5f &&
              std::fabs(control.regionWet - output.regionWet) < 1.0e-5f,
          "timeline returns the exact synchronized control at its frame sample");

    pitch.voiced = false;
    const std::uint64_t start = 5u * 512u;
    const std::uint64_t center = start + 1023u;
    makeWindow(window, start);
    tunex::AnalysisScheduler::WindowTiming timing;
    timing.startSample = start;
    timing.centerSample = center;
    timing.endSample = start + kWindow - 1;
    timing.valid = true;
    before.centerSample = center - 256;
    after.centerSample = center + 256;
    before.startSample = before.centerSample - 127;
    before.endSample = before.centerSample + 128;
    after.startSample = after.centerSample - 127;
    after.endSample = after.centerSample + 128;
    output = pipeline.process(window, kWindow, kRate, pitch, timing,
                              before, after, 512.0f * 1000.0f / kRate,
                              regionSettings, pitchSettings, marks,
                              tunex::PitchMarkGenerator::MaxMarks);
    check(output.valid && output.controlPushed &&
              output.pitchRatio == 1.0f && output.regionWet == 0.0f &&
              output.requiresRendererReset,
          "unvoiced analysis emits unity/dry control and requests renderer reset");

    pipeline.reset();
    check(pipeline.timeline().empty(),
          "reset clears both pitch-mark continuity and synchronized controls");

    std::printf("\n%d failure(s)\n", failures);
    return failures == 0 ? 0 : 1;
}
