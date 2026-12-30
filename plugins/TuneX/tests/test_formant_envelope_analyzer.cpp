#include "../src/dsp/FormantEnvelopeAnalyzer.h"
#include <limits>
#include "../src/dsp/FormantTracker.h"

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <vector>

namespace
{
constexpr float kPi = 3.14159265358979323846f;
constexpr float kDefaultRate = 16000.0f;

std::vector<float> makeVowel(float sampleRate = kDefaultRate,
                             int sampleCount = 2048,
                             const float* customFrequencies = nullptr)
{
    std::vector<float> output(static_cast<std::size_t>(sampleCount));
    std::uint32_t state = 0x2468ACE1u;
    float y1[3]{};
    float y2[3]{};
    const float defaultFrequencies[3] = {700.0f, 1300.0f, 2700.0f};
    const float* frequencies = customFrequencies != nullptr
        ? customFrequencies : defaultFrequencies;
    const float baseRadii[3] = {0.94f, 0.94f, 0.92f};

    for (int i = 0; i < sampleCount; ++i)
    {
        state = state * 1664525u + 1013904223u;
        float value = static_cast<float>((state >> 8) & 0x00FFFFFFu) /
                      8388607.5f - 1.0f;
        value *= 0.12f;

        for (int formant = 0; formant < 3; ++formant)
        {
            const float radius = std::pow(
                baseRadii[formant], kDefaultRate / sampleRate);
            const float angle = 2.0f * kPi * frequencies[formant] / sampleRate;
            const float a1 = 2.0f * radius * std::cos(angle);
            const float a2 = -radius * radius;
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

std::vector<float> makePeriodicVowel(float sampleRate, float fundamentalHz,
                                     int sampleCount, float phaseOffset = 0.17f)
{
    constexpr float pi = 3.14159265358979323846f;
    const float frequencies[3] = {700.0f, 1300.0f, 2700.0f};
    const float radii[3] = {0.94f, 0.94f, 0.92f};
    float y1[3]{};
    float y2[3]{};
    std::vector<float> output(static_cast<std::size_t>(sampleCount));
    const int harmonicCount = static_cast<int>(sampleRate * 0.5f / fundamentalHz);
    for (int i = 0; i < sampleCount; ++i)
    {
        float value = 0.0f;
        for (int harmonic = 1; harmonic <= harmonicCount; ++harmonic)
        {
            const float phase = 2.0f * pi * fundamentalHz *
                static_cast<float>(harmonic * i) / sampleRate;
            value += 0.01f * std::sin(phase + phaseOffset * harmonic) /
                     static_cast<float>(harmonic);
        }
        for (int formant = 0; formant < 3; ++formant)
        {
            const float angle = 2.0f * pi * frequencies[formant] / sampleRate;
            const float a1 = 2.0f * radii[formant] * std::cos(angle);
            const float a2 = -radii[formant] * radii[formant];
            const float filtered = value + a1 * y1[formant] + a2 * y2[formant];
            y2[formant] = y1[formant];
            y1[formant] = filtered;
            value = filtered;
        }
        output[static_cast<std::size_t>(i)] = value;
    }
    return output;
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

    auto dcOffsetVowel = vowel;
    for (float& sample : dcOffsetVowel)
        sample += 0.25f;
    const auto dcOffsetResult = analyzer.process(
        dcOffsetVowel.data(), static_cast<int>(dcOffsetVowel.size()),
        kDefaultRate, 0.95f, 9000);
    bool dcF1 = false;
    bool dcF2 = false;
    bool dcF3 = false;
    for (int i = 0; i < dcOffsetResult.formantCount; ++i)
    {
        const float frequency = dcOffsetResult.formants[i].frequencyHz;
        dcF1 = dcF1 || std::fabs(frequency - 700.0f) < 220.0f;
        dcF2 = dcF2 || std::fabs(frequency - 1300.0f) < 300.0f;
        dcF3 = dcF3 || std::fabs(frequency - 2700.0f) < 500.0f;
    }
    check(dcOffsetResult.valid && dcF1 && dcF2 && dcF3,
          "rejects DC offset influence on synthetic resonance candidates");
    check(std::fabs(dcOffsetResult.rms - result.rms) < 1.0e-5f,
          "reports AC RMS consistently when a DC offset is present");
    std::vector<float> dcOnly(vowel.size(), 0.25f);
    const auto dcOnlyResult = analyzer.process(
        dcOnly.data(), static_cast<int>(dcOnly.size()), kDefaultRate,
        0.95f, 9004);
    check(!dcOnlyResult.valid && dcOnlyResult.formantCount == 0 &&
          dcOnlyResult.rms == 0.0f,
          "rejects a DC-only frame and reports zero AC RMS");

    auto gainScaledVowel = vowel;
    for (float& sample : gainScaledVowel)
        sample *= 0.25f;
    const auto gainScaledResult = analyzer.process(
        gainScaledVowel.data(), static_cast<int>(gainScaledVowel.size()),
        kDefaultRate, 0.95f, 9005);
    bool gainInvariant = gainScaledResult.valid &&
                         gainScaledResult.formantCount == result.formantCount;
    for (int i = 0; gainInvariant && i < result.formantCount; ++i)
    {
        gainInvariant = std::fabs(
            gainScaledResult.formants[i].frequencyHz -
            result.formants[i].frequencyHz) < 2.0f &&
            std::fabs(gainScaledResult.formants[i].confidence -
                      result.formants[i].confidence) < 0.02f;
    }
    check(gainInvariant,
          "keeps resonance frequency and confidence stable under input gain scaling");

    // Exercise gain invariance over a wide but representable amplitude range.
    // The analyzer must not silently change its resonance model merely because
    // a host supplies a much hotter or quieter floating-point signal.
    bool wideGainInvariant = true;
    for (const float gain : {0.01f, 0.1f, 10.0f, 1000.0f,
                             100000.0f, 1.0e8f, 1.0e12f, 1.0e15f})
    {
        auto scaled = vowel;
        for (float& sample : scaled)
            sample *= gain;
        const auto scaledResult = analyzer.process(
            scaled.data(), static_cast<int>(scaled.size()),
            kDefaultRate, 0.95f, 9050);
        wideGainInvariant = wideGainInvariant && scaledResult.valid &&
                            scaledResult.formantCount == result.formantCount &&
                            std::isfinite(scaledResult.rms);
        for (int i = 0; wideGainInvariant && i < result.formantCount; ++i)
        {
            wideGainInvariant =
                std::isfinite(scaledResult.formants[i].frequencyHz) &&
                std::isfinite(scaledResult.formants[i].bandwidthHz) &&
                std::isfinite(scaledResult.formants[i].prominenceDb) &&
                std::isfinite(scaledResult.formants[i].confidence) &&
                std::fabs(scaledResult.formants[i].frequencyHz -
                          result.formants[i].frequencyHz) < 2.0f &&
                std::fabs(scaledResult.formants[i].confidence -
                          result.formants[i].confidence) < 0.02f;
        }
    }
    check(wideGainInvariant,
          "keeps LPC resonance estimates stable across a wide input-gain range");

    const float alternateFrequencies[3] = {500.0f, 1700.0f, 3200.0f};
    const auto alternateVowel = makeVowel(
        kDefaultRate, 2048, alternateFrequencies);
    const auto alternateResult = analyzer.process(
        alternateVowel.data(), static_cast<int>(alternateVowel.size()),
        kDefaultRate, 0.95f, 12288);
    bool alternateF1 = false;
    bool alternateF2 = false;
    bool alternateF3 = false;
    for (int i = 0; i < alternateResult.formantCount; ++i)
    {
        const float frequency = alternateResult.formants[i].frequencyHz;
        alternateF1 = alternateF1 || std::fabs(frequency - 500.0f) < 220.0f;
        alternateF2 = alternateF2 || std::fabs(frequency - 1700.0f) < 350.0f;
        alternateF3 = alternateF3 || std::fabs(frequency - 3200.0f) < 550.0f;
    }
    check(alternateResult.valid && alternateF1 && alternateF2 && alternateF3,
          "tracks a second synthetic vowel with a different resonance layout");

    const float voicedFundamentals[] = {100.0f, 220.0f, 350.0f};
    for (const float fundamental : voicedFundamentals)
    {
        const auto periodic = makePeriodicVowel(16000.0f, fundamental, 4096);
        const auto detected = analyzer.process(
            periodic.data(), static_cast<int>(periodic.size()), 16000.0f,
            0.95f, 20000u + static_cast<std::uint64_t>(fundamental));
        bool first = false;
        bool second = false;
        bool third = false;
        for (int i = 0; i < detected.formantCount; ++i)
        {
            const float frequency = detected.formants[i].frequencyHz;
            first = first || std::fabs(frequency - 700.0f) < 260.0f;
            second = second || std::fabs(frequency - 1300.0f) < 360.0f;
            third = third || std::fabs(frequency - 2700.0f) < 560.0f;
        }
        const bool requiresThird = fundamental <= 100.0f;
        char label[128]{};
        std::snprintf(label, sizeof(label),
                      requiresThird
                          ? "finds three broad resonances with periodic %.0f Hz excitation"
                          : "finds the first two broad resonances with periodic %.0f Hz excitation",
                      fundamental);
        const bool passed = detected.valid && detected.rms > 0.0001f &&
                            first && second && (!requiresThird || third);
        if (!passed)
        {
            std::printf("DEBUG f0=%.0f rms=%.6f count=%d candidates:",
                        fundamental, detected.rms, detected.formantCount);
            for (int i = 0; i < detected.formantCount; ++i)
                std::printf(" %.1fHz/%.2f", detected.formants[i].frequencyHz,
                            detected.formants[i].confidence);
            std::printf("\n");
        }
        check(passed, label);
    }

    // LPC order sweep is diagnostic only: the production default remains
    // sample-rate-derived. Do not promote a higher order without the full
    // broadband, periodic, noise and real-voice validation set.
    for (const float fundamental : {220.0f, 350.0f})
    {
        const auto periodic = makePeriodicVowel(16000.0f, fundamental, 4096);
        for (const int order : {12, 16, 20, 24, 28, 32, 36, 40, 48})
        {
            const auto detected = analyzer.process(
                periodic.data(), static_cast<int>(periodic.size()),
                16000.0f, 0.95f, 45000u + static_cast<std::uint64_t>(order),
                order);
            bool first = false;
            bool second = false;
            bool third = false;
            for (int i = 0; i < detected.formantCount; ++i)
            {
                const float frequency = detected.formants[i].frequencyHz;
                first = first || std::fabs(frequency - 700.0f) < 260.0f;
                second = second || std::fabs(frequency - 1300.0f) < 360.0f;
                third = third || std::fabs(frequency - 2700.0f) < 560.0f;
            }
            std::printf(
                "FORMANT_ORDER_SWEEP f0=%.0f order=%d valid=%d count=%d f1=%d f2=%d f3=%d peaks=",
                fundamental, order, detected.valid ? 1 : 0,
                detected.formantCount, first ? 1 : 0, second ? 1 : 0,
                third ? 1 : 0);
            if (order == 20)
            {
                char label[112]{};
                std::snprintf(label, sizeof(label),
                              "order 20 resolves all three synthetic resonances at %.0f Hz F0",
                              fundamental);
                check(detected.valid && first && second && third, label);
            }
            for (int i = 0; i < detected.formantCount; ++i)
                std::printf("%.0f/%.2f%s", detected.formants[i].frequencyHz,
                            detected.formants[i].confidence,
                            i + 1 == detected.formantCount ? "" : ",");
            std::printf("\n");
        }
    }
    // Negative controls for the diagnostic order sweep: higher LPC orders
    // must not turn broadband or low-pass noise into a stack of resonances.
    std::vector<float> whiteNoise(4096);
    std::vector<float> coloredNoise(4096);
    std::uint32_t noiseState = 0x51A7C0DEu;
    float lowpass = 0.0f;
    for (std::size_t i = 0; i < whiteNoise.size(); ++i)
    {
        noiseState = noiseState * 1664525u + 1013904223u;
        const float noise = static_cast<float>((noiseState >> 8) & 0x00FFFFFFu) /
                            8388607.5f - 1.0f;
        whiteNoise[i] = noise;
        lowpass += 0.12f * (noise - lowpass);
        coloredNoise[i] = lowpass;
    }
    for (const int order : {12, 16, 20, 24, 28, 32, 40, 48})
    {
        const auto whiteResult = analyzer.process(
            whiteNoise.data(), static_cast<int>(whiteNoise.size()),
            kDefaultRate, 0.95f, 46000u + static_cast<std::uint64_t>(order),
            order);
        const auto coloredResult = analyzer.process(
            coloredNoise.data(), static_cast<int>(coloredNoise.size()),
            kDefaultRate, 0.95f, 47000u + static_cast<std::uint64_t>(order),
            order);
        std::printf(
            "FORMANT_ORDER_NOISE order=%d white=%d colored=%d\n",
            order, whiteResult.formantCount, coloredResult.formantCount);
        char label[112]{};
        std::snprintf(label, sizeof(label),
                      "keeps order %d noise candidates bounded", order);
        if (order <= 20)
            check(whiteResult.formantCount <= 1 &&
                  coloredResult.formantCount <= 1, label);
    }
    const auto invalidLowOrder = analyzer.process(
        vowel.data(), static_cast<int>(vowel.size()), kDefaultRate,
        0.95f, 9001, 7);
    const auto invalidHighOrder = analyzer.process(
        vowel.data(), static_cast<int>(vowel.size()), kDefaultRate,
        0.95f, 9002, 49);
    check(!invalidLowOrder.valid && !invalidHighOrder.valid,
          "rejects LPC order overrides outside the bounded experimental range");
    const auto defaultOrderResult = analyzer.process(
        vowel.data(), static_cast<int>(vowel.size()), kDefaultRate,
        0.95f, 9003);
    check(defaultOrderResult.valid && defaultOrderResult.formantCount == result.formantCount,
          "keeps the production LPC order unchanged when no override is supplied");

    // Analyzer candidates are not automatically accepted as tracks: the
    // current confidence gate intentionally drops weak peaks.
    for (const float fundamental : {220.0f, 350.0f})
    {
        const auto periodic = makePeriodicVowel(16000.0f, fundamental, 4096);
        const auto detected = analyzer.process(
            periodic.data(), static_cast<int>(periodic.size()),
            16000.0f, 0.95f, 49000u +
            static_cast<std::uint64_t>(fundamental), 20);
        tunex::FormantTracker tracker;
        tracker.configure(16000.0f);
        const auto tracked = tracker.process(detected);
        std::printf("FORMANT_ORDER_TRACK f0=%.0f analyzer=%d tracker=%d\n",
                    fundamental, detected.formantCount, tracked.formantCount);
        bool weakUpperCandidate = false;
        for (int i = 0; i < detected.formantCount; ++i)
        {
            weakUpperCandidate = weakUpperCandidate ||
                (detected.formants[i].frequencyHz > 2000.0f &&
                 detected.formants[i].confidence < 0.10f);
        }
        // At 220 Hz, the F1/F3 candidates are below the current
        // confidence floor; at 350 Hz, the upper candidate is also too weak.
        // Keep the admission gate strict and make the limitation explicit.
        const int expectedTracks = fundamental < 300.0f ? 1 : 2;
        char label[112]{};
        std::snprintf(label, sizeof(label),
                      "order 20 confidence gate retains %d supported tracks at %.0f Hz F0",
                      expectedTracks, fundamental);
        check(detected.formantCount == 3 && weakUpperCandidate &&
              tracked.formantCount == expectedTracks, label);
    }

    // A real source has no fixed harmonic phase pattern. Check that the
    // promising order-20 result is not tied to the one synthetic phase seed.
    for (const float fundamental : {220.0f, 350.0f})
    {
        for (const float phaseOffset : {0.0f, 0.17f, 0.39f, 0.71f})
        {
            const auto periodic = makePeriodicVowel(
                16000.0f, fundamental, 4096, phaseOffset);
            const auto detected = analyzer.process(
                periodic.data(), static_cast<int>(periodic.size()),
                16000.0f, 0.95f, 48000u +
                static_cast<std::uint64_t>(fundamental * 10.0f + phaseOffset * 100.0f),
                20);
            bool first = false;
            bool second = false;
            bool third = false;
            for (int i = 0; i < detected.formantCount; ++i)
            {
                const float frequency = detected.formants[i].frequencyHz;
                first = first || std::fabs(frequency - 700.0f) < 260.0f;
                second = second || std::fabs(frequency - 1300.0f) < 360.0f;
                third = third || std::fabs(frequency - 2700.0f) < 560.0f;
            }
            std::printf(
                "FORMANT_PHASE_SWEEP f0=%.0f phase=%.2f count=%d f1=%d f2=%d f3=%d\n",
                fundamental, phaseOffset, detected.formantCount,
                first ? 1 : 0, second ? 1 : 0, third ? 1 : 0);
            char label[120]{};
            std::snprintf(label, sizeof(label),
                          "order 20 retains all three resonances at %.0f Hz with phase %.2f",
                          fundamental, phaseOffset);
            check(detected.valid && first && second && third, label);
        }
    }

    // Frame-length sweep: longer voiced context may improve upper-resonance
    // resolution, but must not be assumed to do so. Record F3 explicitly.
    for (const float fundamental : {220.0f, 350.0f})
    {
        for (const int frameLength : {2048, 3072, 4096})
        {
            const auto periodic = makePeriodicVowel(
                16000.0f, fundamental, frameLength);
            const auto detected = analyzer.process(
                periodic.data(), frameLength, 16000.0f, 0.95f,
                50000u + static_cast<std::uint64_t>(frameLength));
            bool first = false;
            bool second = false;
            bool third = false;
            for (int i = 0; i < detected.formantCount; ++i)
            {
                const float frequency = detected.formants[i].frequencyHz;
                first = first || std::fabs(frequency - 700.0f) < 260.0f;
                second = second || std::fabs(frequency - 1300.0f) < 360.0f;
                third = third || std::fabs(frequency - 2700.0f) < 560.0f;
            }
            std::printf(
                "FORMANT_FRAME_SWEEP f0=%.0f samples=%d count=%d f1=%d f2=%d f3=%d\n",
                fundamental, frameLength, detected.formantCount,
                first ? 1 : 0, second ? 1 : 0, third ? 1 : 0);
            char label[128]{};
            std::snprintf(label, sizeof(label),
                          "retains F1/F2 at %.0f Hz with %d-sample frame",
                          fundamental, frameLength);
            check(detected.valid && first && second, label);
        }
    }

    const float sampleRates[] = {
        8000.0f, 44100.0f, 48000.0f
    };
    for (const float sampleRate : sampleRates)
    {
        const int frameSamples = static_cast<int>(std::lround(
            sampleRate * (2048.0f / 48000.0f)));
        const auto multiRateVowel = makeVowel(sampleRate, frameSamples);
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

        char label[128]{};
        std::snprintf(label, sizeof(label),
                      "tracks synthetic resonance bands at %.0f Hz", sampleRate);
        check(detected.valid && first && second && third, label);

        auto gainScaled = multiRateVowel;
        for (float& sample : gainScaled)
            sample *= 0.25f;
        const auto gainScaledDetection = analyzer.process(
            gainScaled.data(), static_cast<int>(gainScaled.size()),
            sampleRate, 0.95f, 16385);
        bool gainStable = gainScaledDetection.valid &&
                          gainScaledDetection.formantCount == detected.formantCount;
        for (int i = 0; gainStable && i < detected.formantCount; ++i)
        {
            gainStable =
                std::fabs(gainScaledDetection.formants[i].frequencyHz -
                          detected.formants[i].frequencyHz) < 2.0f &&
                std::fabs(gainScaledDetection.formants[i].confidence -
                          detected.formants[i].confidence) < 0.02f;
        }
        std::snprintf(label, sizeof(label),
                      "preserves resonance estimates under gain scaling at %.0f Hz",
                      sampleRate);
        check(gainStable, label);

        auto dcShifted = multiRateVowel;
        for (float& sample : dcShifted)
            sample += 0.125f;
        const auto dcShiftedDetection = analyzer.process(
            dcShifted.data(), static_cast<int>(dcShifted.size()),
            sampleRate, 0.95f, 16386);
        bool dcInvariant = dcShiftedDetection.valid &&
                           dcShiftedDetection.formantCount == detected.formantCount &&
                           std::fabs(dcShiftedDetection.rms - detected.rms) < 1.0e-5f;
        for (int i = 0; dcInvariant && i < detected.formantCount; ++i)
        {
            dcInvariant =
                std::fabs(dcShiftedDetection.formants[i].frequencyHz -
                          detected.formants[i].frequencyHz) < 2.0f &&
                std::fabs(dcShiftedDetection.formants[i].confidence -
                          detected.formants[i].confidence) < 0.02f;
        }
        std::snprintf(label, sizeof(label),
                      "preserves resonance estimates and AC RMS under DC offset at %.0f Hz",
                      sampleRate);
        check(dcInvariant, label);
    }

    const auto badLowRate = analyzer.process(vowel.data(), static_cast<int>(vowel.size()),
                                             7999.0f, 0.9f, 8800);
    const auto badHighRate = analyzer.process(vowel.data(), static_cast<int>(vowel.size()),
                                              48001.0f, 0.9f, 8900);
    const auto badConfidence = analyzer.process(vowel.data(), static_cast<int>(vowel.size()),
                                                kDefaultRate, 1.1f, 8950);
    check(!badLowRate.valid && !badHighRate.valid && !badConfidence.valid,
          "rejects sample rates and voiced confidence outside supported bounds");

    std::vector<float> oversized(
        tunex::FormantEnvelopeAnalyzer::MaxFrameSize + 1, 0.1f);
    const auto tooLarge = analyzer.process(
        oversized.data(), static_cast<int>(oversized.size()),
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

    std::vector<float> extremeFinite(1024, 0.0f);
    for (std::size_t i = 0; i < extremeFinite.size(); ++i)
        extremeFinite[i] = (i & 1u) == 0u
            ? std::numeric_limits<float>::max()
            : -std::numeric_limits<float>::max();
    const auto extreme = analyzer.process(
        extremeFinite.data(), static_cast<int>(extremeFinite.size()),
        kDefaultRate, 0.9f, 11500);
    bool extremeFiniteMetadata = std::isfinite(extreme.rms) &&
                                 std::isfinite(extreme.confidence);
    for (const float value : extreme.envelopeDb)
        extremeFiniteMetadata = extremeFiniteMetadata && std::isfinite(value);
    check(!extreme.valid && extreme.formantCount == 0 &&
          extremeFiniteMetadata,
          "rejects finite extreme-amplitude frames without emitting non-finite metadata");

    const auto shortFrame = analyzer.process(vowel.data(), 128, kDefaultRate, 0.9f, 12000);
    check(!shortFrame.valid, "rejects frames shorter than the analysis minimum");

    std::printf("\n%d failure(s)\n", failures);
    return failures == 0 ? 0 : 1;
}
