#include "../src/dsp/YinDetector.h"
#include "../src/dsp/DetectionProfile.h"

#include <cmath>
#include <cstdint>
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
        constexpr float lowRate = 16000.0f;
        constexpr float highTone = 880.0f;
        std::vector<float> signal(2048);
        for (int i = 0; i < static_cast<int>(signal.size()); ++i)
            signal[static_cast<size_t>(i)] =
                0.7f * std::sin(2.0f * kPi * highTone * i / lowRate);
        const auto result = detector.estimate(signal.data(),
                                               static_cast<int>(signal.size()),
                                               lowRate, 50.0f, 1000.0f);
        const bool ok = result.voiced && near(result.frequencyHz, highTone, 20.0f) &&
                        result.decimationFactor == 2;
        std::printf("%s 16 kHz factor-2 880 Hz -> %.2f Hz (factor %d)\\n",
                    ok ? "PASS" : "FAIL", result.frequencyHz,
                    result.decimationFactor);
        if (!ok) ++failures;
    }

    {
        constexpr float lowRate = 8000.0f;
        constexpr float highTone = 440.0f;
        std::vector<float> signal(2048);
        for (int i = 0; i < static_cast<int>(signal.size()); ++i)
            signal[static_cast<size_t>(i)] =
                0.7f * std::sin(2.0f * kPi * highTone * i / lowRate);
        const auto result = detector.estimate(signal.data(),
                                               static_cast<int>(signal.size()),
                                               lowRate, 50.0f, 1000.0f);
        const bool ok = result.voiced && near(result.frequencyHz, highTone, 20.0f) &&
                        result.decimationFactor == 1;
        std::printf("%s 8 kHz full-rate 440 Hz -> %.2f Hz (factor %d)\\n",
                    ok ? "PASS" : "FAIL", result.frequencyHz,
                    result.decimationFactor);
        if (!ok) ++failures;
    }

    {
        std::vector<float> noisyVoice(2048);
        unsigned int noiseState = 0x13579BDFu;
        for (int i = 0; i < static_cast<int>(noisyVoice.size()); ++i)
        {
            noiseState = noiseState * 1664525u + 1013904223u;
            const float noise = (static_cast<float>(noiseState >> 8) /
                                 8388607.5f - 1.0f) * 0.55f;
            noisyVoice[static_cast<size_t>(i)] =
                0.4f * std::sin(2.0f * kPi * 220.0f * i / kSampleRate) +
                noise;
        }
        const float pickyPercent = tunex::detectionPercentForProfile(3);
        const float selectivePercent = tunex::detectionPercentForProfile(2);
        const float defaultPercent = tunex::detectionPercentForProfile(1);
        const float unworriedPercent = tunex::detectionPercentForProfile(0);
        const float blindPercent = tunex::detectionPercentForProfile(4);
        const auto picky = detector.estimate(
            noisyVoice.data(), static_cast<int>(noisyVoice.size()),
            kSampleRate, 70.0f, 1000.0f,
            tunex::yinThresholdForDetectionPercent(pickyPercent));
        const auto selective = detector.estimate(
            noisyVoice.data(), static_cast<int>(noisyVoice.size()),
            kSampleRate, 70.0f, 1000.0f,
            tunex::yinThresholdForDetectionPercent(selectivePercent));
        const auto defaultProfile = detector.estimate(
            noisyVoice.data(), static_cast<int>(noisyVoice.size()),
            kSampleRate, 70.0f, 1000.0f,
            tunex::yinThresholdForDetectionPercent(defaultPercent));
        const auto unworried = detector.estimate(
            noisyVoice.data(), static_cast<int>(noisyVoice.size()),
            kSampleRate, 70.0f, 1000.0f,
            tunex::yinThresholdForDetectionPercent(unworriedPercent));
        const auto blind = detector.estimate(
            noisyVoice.data(), static_cast<int>(noisyVoice.size()),
            kSampleRate, 70.0f, 1000.0f,
            tunex::yinThresholdForDetectionPercent(blindPercent));
        const bool ok = !picky.voiced && selective.voiced &&
                        defaultProfile.voiced && unworried.voiced &&
                        blind.voiced && near(blind.frequencyHz, 220.0f, 20.0f) &&
                        tunex::minPitchConfidenceForDetectionPercent(pickyPercent) >
                        tunex::minPitchConfidenceForDetectionPercent(selectivePercent) &&
                        tunex::minPitchConfidenceForDetectionPercent(selectivePercent) >
                        tunex::minPitchConfidenceForDetectionPercent(defaultPercent) &&
                        tunex::minPitchConfidenceForDetectionPercent(defaultPercent) >
                        tunex::minPitchConfidenceForDetectionPercent(unworriedPercent) &&
                        tunex::minPitchConfidenceForDetectionPercent(unworriedPercent) >
                        tunex::minPitchConfidenceForDetectionPercent(blindPercent);
        std::printf("%s Detection profiles: Picky rejects noisy voice; other profiles accept %.2f Hz\\n",
                    ok ? "PASS" : "FAIL", blind.frequencyHz);
        if (!ok) ++failures;
    }

    {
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
