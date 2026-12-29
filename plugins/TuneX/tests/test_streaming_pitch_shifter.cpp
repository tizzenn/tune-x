#include "../src/dsp/StreamingPitchShifter.h"

#include <cmath>
#include <cstdio>
#include <vector>

namespace
{
constexpr double kPi = 3.14159265358979323846;

float estimatePeak(const std::vector<float>& samples,
                   int start,
                   int count,
                   float sampleRate,
                   float minHz,
                   float maxHz)
{
    double bestMagnitude = -1.0;
    float bestFrequency = 0.0f;
    for (float frequency = minHz; frequency <= maxHz; frequency += 2.0f)
    {
        double real = 0.0;
        double imaginary = 0.0;
        for (int i = 0; i < count; ++i)
        {
            const double window = 0.5 - 0.5 *
                std::cos(2.0 * kPi * static_cast<double>(i) /
                         static_cast<double>(count - 1));
            const double phase = 2.0 * kPi * frequency *
                static_cast<double>(i) / static_cast<double>(sampleRate);
            const double value = static_cast<double>(samples[start + i]) * window;
            real += value * std::cos(phase);
            imaginary -= value * std::sin(phase);
        }
        const double magnitude = real * real + imaginary * imaginary;
        if (magnitude > bestMagnitude)
        {
            bestMagnitude = magnitude;
            bestFrequency = frequency;
        }
    }
    return bestFrequency;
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
    constexpr int analysisStart = 12000;
    constexpr int analysisCount = 32000;
    std::vector<float> storage(4096, 0.0f);
    std::vector<float> input(count);
    std::vector<float> output(count);
    for (int i = 0; i < count; ++i)
        input[i] = 0.5f * std::sin(2.0f * static_cast<float>(kPi) * 220.0f *
                                  static_cast<float>(i) / sampleRate);

    tunex::StreamingPitchShifter shifter;
    check(shifter.prepare(sampleRate, storage.data(),
                          static_cast<int>(storage.size())),
          "prepare fixed caller-owned delay memory");
    check(shifter.setPitchRatio(2.0f), "accept upward octave ratio");
    check(shifter.process(input.data(), output.data(), count),
          "process a complete streaming block");
    const float up = estimatePeak(output, analysisStart, analysisCount,
                                  sampleRate, 380.0f, 500.0f);
    check(up >= 420.0f && up <= 460.0f,
          "dual moving heads raise 220 Hz toward 440 Hz");

    shifter.reset();
    check(shifter.setPitchRatio(0.5f), "accept downward octave ratio");
    check(shifter.process(input.data(), output.data(), count),
          "process downward octave");
    const float down = estimatePeak(output, analysisStart, analysisCount,
                                    sampleRate, 70.0f, 170.0f);
    check(down >= 100.0f && down <= 120.0f,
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
