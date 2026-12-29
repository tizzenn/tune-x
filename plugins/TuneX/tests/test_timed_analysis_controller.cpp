#include "../src/dsp/TimedAnalysisController.h"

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

    tunex::TimedAnalysisController controller;
    tunex::CorrectionRegionDetector::Settings settings;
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
    tunex::CorrectionFeatureExtractor::Features after = before;
    after.centerSample = 1279;

    tunex::YinDetector::Result pitch;
    pitch.frequencyHz = 220.0f;
    pitch.confidence = 0.98f;
    pitch.periodicity = 0.98f;
    pitch.voiced = true;

    tunex::TimedAnalysisController::Output output;
    bool ok = controller.process(pitch, timing, before, after, 10.0f, settings, output);
    check(ok && output.valid && output.sample == 1023,
          "joins pitch and features at the pitch-window center");
    for (int i = 0; i < 30; ++i)
        controller.process(pitch, timing, before, after, 10.0f, settings, output);
    check(output.regionWet > 0.93f, "stable voiced vowel opens the wet region");

    controller.reset();
    pitch.voiced = false;
    ok = controller.process(pitch, timing, before, after, 10.0f, settings, output);
    check(ok && output.regionWet == 0.0f, "unvoiced pitch analysis returns to dry");

    controller.reset();
    pitch.voiced = true;
    pitch.confidence = 0.2f;
    ok = controller.process(pitch, timing, before, after, 10.0f, settings, output);
    check(ok && output.regionWet == 0.0f, "low pitch confidence cannot open correction");

    controller.reset();
    pitch.confidence = 0.98f;
    before.highFrequencyRatio = 0.98f;
    after.highFrequencyRatio = 0.98f;
    ok = controller.process(pitch, timing, before, after, 10.0f, settings, output);
    check(ok && output.regionWet < 0.1f, "high-frequency consonant frame rapidly attenuates wet");

    controller.reset();
    after.highFrequencyRatio = 0.1f;
    after.transientStrength = 1.0f;
    ok = controller.process(pitch, timing, before, after, 10.0f, settings, output);
    check(ok && output.regionWet == 0.0f, "strong transient is protected");

    after.transientStrength = 0.05f;
    after.timingValid = false;
    ok = controller.process(pitch, timing, before, after, 10.0f, settings, output);
    check(!ok && !output.valid && output.regionWet == 0.0f,
          "missing feature timing fails safe to dry without stale output");

    after.timingValid = true;
    timing.valid = false;
    ok = controller.process(pitch, timing, before, after, 10.0f, settings, output);
    check(!ok && output.regionWet == 0.0f, "invalid pitch-window timing fails safe to dry");

    std::printf("\n%d failure(s)\n", failures);
    return failures == 0 ? 0 : 1;
}
