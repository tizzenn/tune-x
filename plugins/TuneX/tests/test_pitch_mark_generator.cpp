#include "../src/dsp/PitchMarkGenerator.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <vector>

namespace
{
constexpr float kPi = 3.14159265358979323846f;
constexpr float kRate = 44100.0f;
constexpr int kFrames = 8192;
}

int main()
{
    int failures = 0;
    auto check = [&failures](bool ok, const char* label)
    {
        std::printf("%s %s\n", ok ? "PASS" : "FAIL", label);
        if (!ok) ++failures;
    };

    std::vector<float> signal(kFrames);
    int marks[tunex::PitchMarkGenerator::MaxMarks]{};
    tunex::PitchMarkGenerator generator;

    for (int i = 0; i < kFrames; ++i)
    {
        const float phase = 2.0f * kPi * 220.0f *
                            static_cast<float>(i) / kRate;
        signal[i] = 0.7f * std::sin(phase) +
                    0.2f * std::sin(2.0f * phase) +
                    0.1f * std::sin(3.0f * phase);
    }

    const auto result = generator.generate(signal.data(), kFrames, kRate,
                                           220.0f, marks,
                                           tunex::PitchMarkGenerator::MaxMarks);
    check(result.valid && result.markCount >= 3,
          "periodic harmonic input produces at least three landmarks");
    check(std::fabs(result.periodSamples - kRate / 220.0f) < 0.01f,
          "reported period matches the supplied F0");
    bool increasing = true;
    for (int i = 1; i < result.markCount; ++i)
        increasing = increasing && marks[i] > marks[i - 1];
    check(increasing, "generated marks are strictly increasing");

    const auto shortBuffer = generator.generate(signal.data(), 300, kRate,
                                                220.0f, marks, 64);
    check(!shortBuffer.valid,
          "too few cycles are rejected rather than inventing marks");

    const auto badFrequency = generator.generate(signal.data(), kFrames, kRate,
                                                 0.0f, marks, 64);
    check(!badFrequency.valid, "invalid F0 is rejected");

    const auto badCapacity = generator.generate(signal.data(), kFrames, kRate,
                                                220.0f, marks, 2);
    check(!badCapacity.valid, "insufficient output capacity is rejected");

    // The second harmonic is stronger than the fundamental. A tracker that
    // simply picks the strongest positive peak can lock to the wrong cycle.
    for (int i = 0; i < kFrames; ++i)
    {
        const float phase = 2.0f * kPi * 220.0f *
                            static_cast<float>(i) / kRate;
        signal[i] = 0.18f * std::sin(phase) +
                    0.72f * std::sin(2.0f * phase) +
                    0.10f * std::sin(3.0f * phase);
    }
    const auto harmonicDominant = generator.generate(
        signal.data(), kFrames, kRate, 220.0f, marks,
        tunex::PitchMarkGenerator::MaxMarks);
    check(harmonicDominant.valid && harmonicDominant.markCount >= 3,
          "strong second harmonic still yields a valid landmark track");
    float averagePeriod = 0.0f;
    for (int i = 1; i < harmonicDominant.markCount; ++i)
        averagePeriod += static_cast<float>(marks[i] - marks[i - 1]);
    averagePeriod /= static_cast<float>(harmonicDominant.markCount - 1);
    check(std::fabs(averagePeriod - kRate / 220.0f) < 3.0f,
          "strong second harmonic does not halve the tracked period");

    for (float& sample : signal)
        sample = -sample;
    const auto inverted = generator.generate(
        signal.data(), kFrames, kRate, 220.0f, marks,
        tunex::PitchMarkGenerator::MaxMarks);
    check(inverted.valid && inverted.markCount >= 3,
          "inverted waveform polarity still produces a valid landmark track");

    bool lowFundamentalAcrossPhases = true;
    const float phases[] = {0.0f, 0.5f * kPi, kPi, 1.5f * kPi};
    for (float phaseOffset : phases)
    {
        for (int i = 0; i < 4096; ++i)
        {
            const float phase = 2.0f * kPi * 60.0f *
                static_cast<float>(i) / kRate + phaseOffset;
            signal[i] = 0.65f * std::sin(phase) +
                        0.2f * std::sin(2.0f * phase) +
                        0.1f * std::sin(3.0f * phase);
        }
        const auto low = generator.generate(
            signal.data(), 4096, kRate, 60.0f, marks,
            tunex::PitchMarkGenerator::MaxMarks);
        lowFundamentalAcrossPhases = lowFundamentalAcrossPhases &&
            low.valid && low.markCount >= 3 &&
            std::fabs(low.periodSamples - kRate / 60.0f) < 0.01f;
    }
    check(lowFundamentalAcrossPhases,
          "tracks low 60 Hz fundamentals across different starting phases");

    std::fill(signal.begin(), signal.end(), 0.0f);
    const auto silence = generator.generate(signal.data(), kFrames, kRate,
                                            220.0f, marks, 64);
    check(!silence.valid, "silence is not classified as periodic");

    std::printf("\n%d failure(s)\n", failures);
    return failures == 0 ? 0 : 1;
}
