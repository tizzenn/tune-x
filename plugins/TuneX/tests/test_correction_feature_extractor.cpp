#include "../src/dsp/CorrectionFeatureExtractor.h"

#include <cmath>
#include <cstdio>
#include <vector>

namespace
{
constexpr float kSampleRate = 44100.0f;
constexpr float kPi = 3.14159265358979323846f;
std::vector<float> tone(float hz, int count, float amplitude = 0.5f)
{
    std::vector<float> samples(static_cast<size_t>(count));
    for (int i = 0; i < count; ++i)
        samples[static_cast<size_t>(i)] = amplitude * std::sin(2.0f * kPi * hz * i / kSampleRate);
    return samples;
}
}

int main()
{
    tunex::CorrectionFeatureExtractor extractor;
    tunex::CorrectionFeatureExtractor::Settings settings;
    int failures = 0;
    const auto check = [&failures](bool ok, const char* name)
    {
        std::printf("%s %s\n", ok ? "PASS" : "FAIL", name);
        if (!ok) ++failures;
    };

    auto low = tone(220.0f, 256);
    auto lowFeatures = extractor.processHop(low.data(), static_cast<int>(low.size()), kSampleRate, settings);
    check(lowFeatures.rms > 0.3f && lowFeatures.highFrequencyRatio < 0.15f,
          "low periodic tone has low upper-band ratio");

    extractor.reset();
    auto high = tone(6000.0f, 256);
    auto highFeatures = extractor.processHop(high.data(), static_cast<int>(high.size()), kSampleRate, settings);
    check(highFeatures.highFrequencyRatio > 0.60f,
          "high-frequency signal produces high upper-band ratio");

    // Broadband fricative-like noise should be distinguishable from a
    // periodic vowel even when both occupy the same vocal input channel.
    extractor.reset();
    std::vector<float> fricative(1024);
    std::uint32_t noiseState = 0x13579BDFu;
    for (float& sample : fricative)
    {
        noiseState = noiseState * 1664525u + 1013904223u;
        const float noise = static_cast<float>(noiseState & 0x00FFFFFFu) /
                           8388607.5f - 1.0f;
        sample = 0.28f * noise;
    }
    const auto fricativeFeatures = extractor.processHop(
        fricative.data(), static_cast<int>(fricative.size()),
        kSampleRate, settings);
    check(fricativeFeatures.rms > 0.1f &&
          fricativeFeatures.highFrequencyRatio > 0.45f,
          "broadband fricative-like noise raises the upper-band protection feature");

    extractor.reset();
    std::vector<float> vowelThenFricative(1024);
    for (int i = 0; i < 1024; ++i)
    {
        const float vowel = 0.28f * std::sin(2.0f * kPi * 220.0f *
                                             i / kSampleRate);
        vowelThenFricative[static_cast<std::size_t>(i)] = vowel;
    }
    const auto vowelFeatures = extractor.processHop(
        vowelThenFricative.data(), static_cast<int>(vowelThenFricative.size()),
        kSampleRate, settings);
    check(vowelFeatures.highFrequencyRatio < 0.15f,
          "periodic vowel retains a low upper-band protection feature");

    extractor.reset();
    std::vector<float> silence(256, 0.0f);
    extractor.processHop(silence.data(), static_cast<int>(silence.size()), kSampleRate, settings);
    auto onset = tone(220.0f, 256);
    auto onsetFeatures = extractor.processHop(onset.data(), static_cast<int>(onset.size()), kSampleRate, settings);
    check(onsetFeatures.transientStrength > 0.5f, "sudden voiced onset is detected as transient");

    for (int i = 0; i < 80; ++i)
        onsetFeatures = extractor.processHop(onset.data(), static_cast<int>(onset.size()), kSampleRate, settings);
    check(onsetFeatures.transientStrength < 0.2f, "steady voiced signal is no longer transient");

    const auto timed = extractor.processHopAt(onset.data(), static_cast<int>(onset.size()),
        kSampleRate, settings, 4096);
    check(timed.timingValid && timed.startSample == 4096 &&
          timed.centerSample == 4223 && timed.endSample == 4351,
          "hop features carry exact absolute sample timing");

    std::printf("\n%d failure(s)\n", failures);
    return failures == 0 ? 0 : 1;
}
