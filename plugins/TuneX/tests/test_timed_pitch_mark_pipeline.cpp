#include "../src/dsp/TimedPitchMarkPipeline.h"

#include <cmath>
#include <cstdio>
#include <cstdint>

namespace
{
constexpr float kPi = 3.14159265358979323846f;
constexpr float kRate = 44100.0f;
constexpr int kWindow = 2048;
}

int main()
{
    int failures = 0;
    const auto check = [&failures](bool ok, const char* label)
    {
        std::printf("%s %s\n", ok ? "PASS" : "FAIL", label);
        if (!ok) ++failures;
    };

    float samples[kWindow]{};
    std::uint64_t marks[tunex::PitchMarkGenerator::MaxMarks]{};
    tunex::TimedPitchMarkPipeline pipeline;
    check(pipeline.configure(), "configures timed pitch-mark pipeline");

    tunex::YinDetector::Result pitch;
    pitch.frequencyHz = 220.0f;
    pitch.confidence = 0.98f;
    pitch.periodicity = 0.98f;
    pitch.voiced = true;

    tunex::AnalysisScheduler::WindowTiming timing;
    timing.valid = true;
    timing.startSample = 0;
    timing.endSample = kWindow - 1;
    timing.centerSample = (kWindow - 1) / 2;

    for (int i = 0; i < kWindow; ++i)
    {
        const float phase = 2.0f * kPi * 220.0f *
                            static_cast<float>(i) / kRate;
        samples[i] = 0.7f * std::sin(phase) +
                     0.2f * std::sin(2.0f * phase) +
                     0.1f * std::sin(3.0f * phase);
    }

    auto output = pipeline.process(samples, kWindow, kRate, pitch, timing,
                                   marks, tunex::PitchMarkGenerator::MaxMarks);
    bool firstMarksBeforeCenter = output.valid && output.markCount >= 3;
    for (int i = 0; i < output.markCount; ++i)
        firstMarksBeforeCenter = firstMarksBeforeCenter &&
            marks[i] <= timing.centerSample;
    check(firstMarksBeforeCenter && marks[0] >= timing.startSample,
          "first timed window emits only absolute marks at or before its control center");

    const std::uint64_t lastFirst = output.lastMark;
    timing.startSample = 512;
    timing.centerSample = timing.startSample + (kWindow - 1) / 2;
    timing.endSample = timing.startSample + kWindow - 1;
    for (int i = 0; i < kWindow; ++i)
    {
        const int absolute = static_cast<int>(timing.startSample) + i;
        const float phase = 2.0f * kPi * 220.0f *
                            static_cast<float>(absolute) / kRate;
        samples[i] = 0.7f * std::sin(phase) +
                     0.2f * std::sin(2.0f * phase) +
                     0.1f * std::sin(3.0f * phase);
    }
    output = pipeline.process(samples, kWindow, kRate, pitch, timing,
                              marks, tunex::PitchMarkGenerator::MaxMarks);
    bool strictlyNew = output.valid;
    for (int i = 0; i < output.markCount; ++i)
        strictlyNew = strictlyNew && marks[i] > lastFirst &&
            (i == 0 || marks[i] > marks[i - 1]);
    check(strictlyNew && output.lastMark <= timing.centerSample,
          "overlapping windows emit only new landmarks no later than the current control center");

    pitch.voiced = false;
    output = pipeline.process(samples, kWindow, kRate, pitch, timing, marks, tunex::PitchMarkGenerator::MaxMarks);
    check(output.valid && output.requiresRendererReset,
          "unvoiced analysis flushes the mark stream and requests renderer reset");

    pitch.voiced = true;
    pitch.confidence = 0.2f;
    output = pipeline.process(samples, kWindow, kRate, pitch, timing,
                              marks, tunex::PitchMarkGenerator::MaxMarks);
    check(output.valid && output.requiresRendererReset && output.markCount == 0,
          "low-confidence voiced frame flushes without landmark generation");

    pitch.confidence = 0.98f;
    pitch.voiced = true;
    output = pipeline.process(samples, kWindow, kRate, pitch, timing,
                              marks, tunex::PitchMarkGenerator::MaxMarks);
    check(output.valid && output.markCount >= 3,
          "restarts landmark stream after voiced audio returns");

    timing.centerSample = timing.endSample + 1;
    output = pipeline.process(samples, kWindow, kRate, pitch, timing,
                              marks, tunex::PitchMarkGenerator::MaxMarks);
    check(!output.valid,
          "rejects a control center outside the analysis window");

    timing.centerSample = timing.startSample + (kWindow - 1) / 2;
    timing.valid = false;
    output = pipeline.process(samples, kWindow, kRate, pitch, timing,
                              marks, tunex::PitchMarkGenerator::MaxMarks);
    check(!output.valid,
          "invalid absolute timing rejects the analysis frame");

    std::printf("\n%d failure(s)\n", failures);
    return failures == 0 ? 0 : 1;
}
