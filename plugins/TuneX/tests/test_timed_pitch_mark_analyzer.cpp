#include "../src/dsp/TimedPitchMarkAnalyzer.h"

#include <cmath>
#include <cstdio>
#include <cstdint>
#include <limits>

namespace
{
constexpr float kPi = 3.14159265358979323846f;
constexpr float kRate = 44100.0f;
constexpr int kFrames = 4096;
}

int main()
{
    int failures = 0;
    const auto check = [&failures](bool ok, const char* label)
    {
        std::printf("%s %s\n", ok ? "PASS" : "FAIL", label);
        if (!ok) ++failures;
    };

    float input[kFrames]{};
    std::uint64_t marks[tunex::PitchMarkGenerator::MaxMarks]{};
    for (int i = 0; i < kFrames; ++i)
    {
        const float phase = 2.0f * kPi * 220.0f *
                            static_cast<float>(i) / kRate;
        input[i] = 0.7f * std::sin(phase) +
                   0.2f * std::sin(2.0f * phase) +
                   0.1f * std::sin(3.0f * phase);
    }

    tunex::TimedPitchMarkAnalyzer analyzer;
    auto result = analyzer.analyze(input, kFrames, kRate, 220.0f, 10000,
                                  marks, tunex::PitchMarkGenerator::MaxMarks);
    check(result.valid && result.markCount >= 3,
          "generates absolute marks from a timed F0 analysis window");
    check(result.valid &&
          std::fabs(result.periodSamples - kRate / 220.0f) < 0.01f,
          "preserves the expected source period");

    bool ordered = true;
    for (int i = 1; i < result.markCount; ++i)
        ordered = ordered && marks[i] > marks[i - 1];
    check(ordered && marks[0] >= 10000,
          "returns strictly increasing absolute sample positions");

    std::uint64_t second[tunex::PitchMarkGenerator::MaxMarks]{};
    const auto overlap = analyzer.analyze(input, kFrames, kRate, 220.0f,
                                          10512, second,
                                          tunex::PitchMarkGenerator::MaxMarks);
    check(overlap.valid && overlap.markCount >= 3 && second[0] >= 10512,
          "supports overlapping windows with distinct absolute origins");

    const auto invalid = analyzer.analyze(input, kFrames, kRate, 0.0f, 10000,
                                          marks, tunex::PitchMarkGenerator::MaxMarks);
    check(!invalid.valid, "rejects invalid F0 estimates");

    const auto overflow = analyzer.analyze(
        input, kFrames, kRate, 220.0f,
        std::numeric_limits<std::uint64_t>::max() - 10,
        marks, tunex::PitchMarkGenerator::MaxMarks);
    check(!overflow.valid, "rejects absolute sample-index overflow");

    std::printf("\n%d failure(s)\n", failures);
    return failures == 0 ? 0 : 1;
}
