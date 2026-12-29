#include "../src/dsp/OfflinePsolaPipeline.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <vector>

namespace
{
constexpr float kPi = 3.14159265358979323846f;
constexpr float kRate = 44100.0f;
constexpr int kFrames = 8192;

float estimateFrequency(const std::vector<float>& signal)
{
    int crossings = 0;
    const int start = 1000;
    const int end = static_cast<int>(signal.size()) - 1000;
    for (int i = start + 1; i < end; ++i)
        if (signal[i - 1] <= 0.0f && signal[i] > 0.0f)
            ++crossings;
    return static_cast<float>(crossings) * kRate /
           static_cast<float>(end - start);
}
}

int main()
{
    int failures = 0;
    auto check = [&failures](bool ok, const char* label)
    {
        std::printf("%s %s\n", ok ? "PASS" : "FAIL", label);
        if (!ok) ++failures;
    };

    std::vector<float> input(kFrames);
    std::vector<float> output(kFrames);
    for (int i = 0; i < kFrames; ++i)
    {
        const float phase = 2.0f * kPi * 220.0f *
                            static_cast<float>(i) / kRate;
        input[i] = 0.7f * std::sin(phase) +
                   0.2f * std::sin(2.0f * phase) +
                   0.1f * std::sin(3.0f * phase);
    }

    tunex::OfflinePsolaPipeline pipeline;
    const auto up = pipeline.process(input.data(), kFrames, kRate,
                                     220.0f, 2.0f, output.data());
    check(up.valid && up.markCount >= 3 && up.renderedGrains > 0,
          "offline pipeline generates marks and renders PSOLA grains");
    check(std::fabs(estimateFrequency(output) - 440.0f) < 18.0f,
          "complete synthetic pipeline shifts 220 Hz toward 440 Hz");

    const auto down = pipeline.process(input.data(), kFrames, kRate,
                                       220.0f, 0.5f, output.data());
    check(down.valid &&
          std::fabs(estimateFrequency(output) - 110.0f) < 12.0f,
          "complete synthetic pipeline shifts 220 Hz toward 110 Hz");

    const auto unity = pipeline.process(input.data(), kFrames, kRate,
                                        220.0f, 1.0f, output.data());
    check(unity.valid &&
          std::fabs(estimateFrequency(output) - 220.0f) < 8.0f,
          "complete synthetic pipeline preserves pitch at unity ratio");

    std::fill(input.begin(), input.end(), 0.0f);
    const auto silence = pipeline.process(input.data(), kFrames, kRate,
                                          220.0f, 1.5f, output.data());
    bool drySilence = true;
    for (float sample : output)
        drySilence = drySilence && sample == 0.0f;
    check(!silence.valid && drySilence,
          "unvoiced silence falls back to dry output");

    std::printf("\n%d failure(s)\n", failures);
    return failures == 0 ? 0 : 1;
}
