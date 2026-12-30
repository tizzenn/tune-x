#include "../src/dsp/FormantEnvelopeAnalyzer.h"

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <vector>

namespace
{
constexpr float kPi = 3.14159265358979323846f;
constexpr float kDefaultRate = 16000.0f;

std::vector<float> makeVowel(float sampleRate = kDefaultRate)
{
    std::vector<float> output(2048);
    std::uint32_t state = 0x2468ACE1u;
    float y1[3]{};
    float y2[3]{};
    const float frequencies[3] = {700.0f, 1300.0f, 2700.0f};
    // Keep the synthetic resonator bandwidths constant in Hz across rates.
    const float radii[3] = {
        std::exp(-kPi * 315.0f / sampleRate),
        std::exp(-kPi * 315.0f / sampleRate),
        std::exp(-kPi * 424.0f / sampleRate)
    };

    for (int i = 0; i < static_cast<int>(output.size()); ++i)
    {
        state = state * 1664525u + 1013904223u;
        float value = static_cast<float>((state >> 8) & 0x00FFFFFFu) /
                      8388607.5f - 1.0f;
        value *= 0.12f;

        for (int formant = 0; formant < 3; ++formant)
        {
            const float angle = 2.0f * kPi * frequencies[formant] / sampleRate;
            const float a1 = 2.0f * radii[formant] * std::cos(angle);
            const float a2 = -radii[formant] * radii[formant];
            const float filtered = value + a1 * y1[formant] + a2 * y2[formant];
            y2[formant] = y1[formant];
            y1[formant] = filtered;
            value = filtered;
        }
        output[i] = value;
    }
    return output;
}
}

int main()
{
    int failures = 0;
    const auto check = [&failures](bool condition, const char* label)
    {
        std::printf("%s %s\n", condition ? "PASS" : "FAIL", label);
        if (!condition)
            ++failures;
    };

    tunex::FormantEnvelopeAnalyzer analyzer;
    const auto vowel = makeVowel();
    const auto result = analyzer.process(vowel.data(), static_cast<int>(vowel.size()),
                                         kDefaultRate, 0.95f, 8192);

    check(result.valid && result.formantCount >= 2,
          "finds multiple broad resonances in a synthetic voiced frame");
    check(result.centerSample == 8192 && result.rms > 0.001f,
          "preserves source-time timestamp and input level metadata");

    bool nearF1 = false;
    bool nearF2 = false;
    bool nearF3 = false;
    for (int i = 0; i < result.formantCount; ++i)
    {
        const float frequency = result.formants[i].frequencyHz;
        nearF1 = nearF1 || std::fabs(frequency - 700.0f) < 220.0f;
        nearF2 = nearF2 || std::fabs(frequency - 1300.0f) < 300.0f;
        nearF3 = nearF3 || std::fabs(frequency - 2700.0f) < 500.0f;
        check(result.formants[i].bandwidthHz >= 40.0f &&
              result.formants[i].bandwidthHz <= 1200.0f &&
              result.formants[i].confidence >= 0.0f &&
              result.formants[i].confidence <= 1.0f,
              "returns bounded resonance bandwidth and confidence");
    }
    check(nearF1 && nearF2 && nearF3,
          "resonance candidates remain near the three synthetic vocal peaks");

    const float sampleRates[] = {8000.0f, 32000.0f, 44100.0f, 48000.0f, 88200.0f, 96000.0f};
    for (const float sampleRate : sampleRates)
    {
        const auto multiRateVowel = makeVowel(sampleRate);
        const auto detected = analyzer.process(
            multiRateVowel.data(), static_cast<int>(multiRateVowel.size()),
            sampleRate, 0.95f, 16384);

        bool first = false;
        bool second = false;
        bool third = false;
        for (int i = 0; i < detected.formantCount; ++i)
        {
            const float frequency = detected.formants[i].frequencyHz;
            first = first || std::fabs(frequency - 700.0f) < 250.0f;
            second = second || std::fabs(frequency - 1300.0f) < 350.0f;
            third = third || std::fabs(frequency - 2700.0f) < 550.0f;
        }
        std::printf("LPC %.0fHz valid=%d count=%d:", sampleRate,
                    detected.valid, detected.formantCount);
        for (int i = 0; i < detected.formantCount; ++i)
            std::printf(" %.0f", detected.formants[i].frequencyHz);
        std::printf("\\n");
        char label[128]{};
        std::snprintf(label, sizeof(label),
                      "tracks synthetic resonance bands at %.0f Hz", sampleRate);
        check(detected.valid && first && second && third, label);
    }

    const auto badLowRate = analyzer.process(vowel.data(), static_cast<int>(vowel.size()),
                                             7999.0f, 0.9f, 8800);
    const auto badHighRate = analyzer.process(vowel.data(), static_cast<int>(vowel.size()),
                                              96001.0f, 0.9f, 8900);
    const auto badConfidence = analyzer.process(vowel.data(), static_cast<int>(vowel.size()),
                                                kDefaultRate, 1.1f, 8950);
    check(!badLowRate.valid && !badHighRate.valid && !badConfidence.valid,
          "rejects sample rates and voiced confidence outside supported bounds");

    std::vector<float> oversized(tunex::FormantEnvelopeAnalyzer::MaxFrameSize + 1, 0.1f);
    const auto tooLarge = analyzer.process(oversized.data(), static_cast<int>(oversized.size()),
                                           kDefaultRate, 0.9f, 8975);
    check(!tooLarge.valid, "rejects frames larger than the fixed analysis workspace");

    const auto unvoiced = analyzer.process(vowel.data(), static_cast<int>(vowel.size()),
                                           kDefaultRate, 0.1f, 9000);
    check(!unvoiced.valid && unvoiced.formantCount == 0,
          "rejects frames below the voiced-confidence gate");

    std::vector<float> silence(1024, 0.0f);
    const auto quiet = analyzer.process(silence.data(), static_cast<int>(silence.size()),
                                        kDefaultRate, 1.0f, 10000);
    check(!quiet.valid, "rejects silence without producing formant candidates");

    std::vector<float> invalid(512, 0.1f);
    invalid[100] = std::nanf("");
    const auto nonFinite = analyzer.process(invalid.data(), static_cast<int>(invalid.size()),
                                            kDefaultRate, 0.9f, 11000);
    check(!nonFinite.valid, "rejects non-finite input samples");

    const auto shortFrame = analyzer.process(vowel.data(), 128, kDefaultRate, 0.9f, 12000);
    check(!shortFrame.valid, "rejects frames shorter than the analysis minimum");

    std::printf("\n%d failure(s)\n", failures);
    return failures == 0 ? 0 : 1;
}
