#include "../src/dsp/YinDetector.h"

#include <cmath>
#include <cstdio>
#include <vector>

namespace
{
constexpr float kSampleRate = 44100.0f;
constexpr float kPi = 3.14159265358979323846f;

std::vector<float> sine(float frequency, int count, float amplitude = 0.7f)
{
    std::vector<float> data(static_cast<size_t>(count));
    for (int i = 0; i < count; ++i)
        data[static_cast<size_t>(i)] = amplitude *
            std::sin(2.0f * kPi * frequency * i / kSampleRate);
    return data;
}

bool near(float actual, float expected, float toleranceCents)
{
    if (actual <= 0.0f)
        return false;
    const float cents = 1200.0f * std::log2(actual / expected);
    return std::fabs(cents) <= toleranceCents;
}
}

int main()
{
    tunex::YinDetector detector;
    int failures = 0;

    for (float frequency : {82.41f, 110.0f, 220.0f, 440.0f, 880.0f})
    {
        const auto signal = sine(frequency, 2048);
        const auto result = detector.estimate(signal.data(),
                                               static_cast<int>(signal.size()),
                                               kSampleRate, 70.0f, 1000.0f);
        const bool ok = result.voiced && near(result.frequencyHz, frequency, 8.0f) &&
                        result.decimationFactor == 4 &&
                        result.analysisSampleCount == 511;
        std::printf("%s sine %.2f Hz -> %.2f Hz (confidence %.3f)\n",
                    ok ? "PASS" : "FAIL", frequency, result.frequencyHz, result.confidence);
        if (!ok) ++failures;
    }

    // A missing fundamental: the 2nd and 3rd harmonics are present, but the
    // periodic waveform still repeats at the fundamental period.
    {
        std::vector<float> signal(2048);
        for (int i = 0; i < static_cast<int>(signal.size()); ++i)
        {
            const float phase = 2.0f * kPi * 110.0f * i / kSampleRate;
            signal[static_cast<size_t>(i)] =
                0.45f * std::sin(2.0f * phase) +
                0.25f * std::sin(3.0f * phase);
        }
        const auto result = detector.estimate(signal.data(),
                                               static_cast<int>(signal.size()),
                                               kSampleRate, 70.0f, 1000.0f);
        const bool ok = result.voiced && near(result.frequencyHz, 110.0f, 15.0f);
        std::printf("%s missing fundamental 110 Hz -> %.2f Hz\n",
                    ok ? "PASS" : "FAIL", result.frequencyHz);
        if (!ok) ++failures;
    }

    {
        constexpr float lowRate = 8000.0f;
        constexpr float highTone = 1200.0f;
        std::vector<float> signal(2048);
        for (int i = 0; i < static_cast<int>(signal.size()); ++i)
            signal[static_cast<size_t>(i)] =
                0.7f * std::sin(2.0f * kPi * highTone * i / lowRate);
        const auto result = detector.estimate(signal.data(),
                                               static_cast<int>(signal.size()),
                                               lowRate, 50.0f, 1300.0f);
        const bool ok = result.voiced && near(result.frequencyHz, highTone, 20.0f) &&
                        result.decimationFactor == 2;
        std::printf("%s 8 kHz decimated 1200 Hz -> %.2f Hz (factor %d)\\n",
                    ok ? "PASS" : "FAIL", result.frequencyHz,
                    result.decimationFactor);
        if (!ok) ++failures;
    }

    {
        constexpr float lowRate = 8000.0f;
        constexpr float highTone = 1800.0f;
        std::vector<float> signal(2048);
        for (int i = 0; i < static_cast<int>(signal.size()); ++i)
            signal[static_cast<size_t>(i)] =
                0.7f * std::sin(2.0f * kPi * highTone * i / lowRate);
        const auto result = detector.estimate(signal.data(),
                                               static_cast<int>(signal.size()),
                                               lowRate, 50.0f, 3000.0f);
        const bool ok = result.voiced && near(result.frequencyHz, highTone, 20.0f) &&
                        result.decimationFactor == 1;
        std::printf("%s 8 kHz full-rate 1800 Hz -> %.2f Hz (factor %d)\\n",
                    ok ? "PASS" : "FAIL", result.frequencyHz,
                    result.decimationFactor);
        if (!ok) ++failures;
    }

    {
        std::vector<float> silence(2048, 0.0f);    {
        std::vector<float> silence(2048, 0.0f);
        const auto result = detector.estimate(silence.data(),
                                               static_cast<int>(silence.size()),
                                               kSampleRate, 70.0f, 1000.0f);
        const bool ok = !result.voiced && result.frequencyHz == 0.0f;
        std::printf("%s silence rejected\n", ok ? "PASS" : "FAIL");
        if (!ok) ++failures;
    }

    {
        std::vector<float> invalid(2048, 0.0f);
        const auto result = detector.estimate(invalid.data(), 16,
                                               kSampleRate, 70.0f, 1000.0f);
        const bool ok = !result.voiced;
        std::printf("%s undersized frame rejected\n", ok ? "PASS" : "FAIL");
        if (!ok) ++failures;
    }

    std::printf("\n%d failure(s)\n", failures);
    return failures == 0 ? 0 : 1;
}
