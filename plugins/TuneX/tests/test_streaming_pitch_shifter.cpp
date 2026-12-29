#include "../src/dsp/StreamingPitchShifter.h"

#include <cmath>
#include <cstdio>
#include <vector>

namespace
{
constexpr float kPi = 3.14159265358979323846f;

float estimateFrequency(const std::vector<float>& samples,
                        int start,
                        int end,
                        float sampleRate)
{
    int crossings = 0;
    for (int i = start + 1; i < end; ++i)
        if (samples[i - 1] <= 0.0f && samples[i] > 0.0f)
            ++crossings;
    return static_cast<float>(crossings) * sampleRate /
           static_cast<float>(end - start);
}
}

int main()
{
    int failures = 0;
    const auto check = [&failures](bool ok, const char* name)
    {
        std::printf("%s %s\n", ok ? "PASS" : "FAIL", name);
        if (!ok) ++failures;
    };

    constexpr float sampleRate = 48000.0f;
    constexpr int count = 48000;
    std::vector<float> storage(4096, 0.0f);
    std::vector<float> input(count);
    std::vector<float> output(count);
    for (int i = 0; i < count; ++i)
        input[i] = 0.5f * std::sin(2.0f * kPi * 220.0f *
                                  static_cast<float>(i) / sampleRate);

    tunex::StreamingPitchShifter shifter;
    check(shifter.prepare(sampleRate, storage.data(),
                          static_cast<int>(storage.size())),
          "prepare fixed caller-owned delay memory");
    check(shifter.setPitchRatio(2.0f), "accept upward octave ratio");
    check(shifter.process(input.data(), output.data(), count),
          "process a complete streaming block");
    const float up = estimateFrequency(output, 12000, 46000, sampleRate);
    check(up > 420.0f && up < 460.0f,
          "dual moving heads raise 220 Hz toward 440 Hz");

    shifter.reset();
    check(shifter.setPitchRatio(0.5f), "accept downward octave ratio");
    check(shifter.process(input.data(), output.data(), count),
          "process downward octave");
    const float down = estimateFrequency(output, 12000, 46000, sampleRate);
    check(down > 100.0f && down < 120.0f,
          "dual moving heads lower 220 Hz toward 110 Hz");

    shifter.reset();
    check(shifter.setPitchRatio(1.0f), "accept unity ratio");
    check(shifter.process(input.data(), output.data(), count),
          "process unity ratio");
    float maxError = 0.0f;
    for (int i = 0; i < count; ++i)
        maxError = std::fmax(maxError, std::fabs(input[i] - output[i]));
    check(maxError == 0.0f, "unity ratio is sample-transparent");

    check(!shifter.setPitchRatio(2.1f), "reject ratio outside safe prototype range");
    std::printf("\n%d failure(s)\n", failures);
    return failures == 0 ? 0 : 1;
}
