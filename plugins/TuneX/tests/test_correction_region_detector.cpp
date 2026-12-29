#include "../src/dsp/CorrectionRegionDetector.h"

#include <cmath>
#include <cstdio>

int main()
{
    tunex::CorrectionRegionDetector detector;
    tunex::CorrectionRegionDetector::Settings settings;
    int failures = 0;
    const auto check = [&failures](bool ok, const char* name)
    {
        std::printf("%s %s\n", ok ? "PASS" : "FAIL", name);
        if (!ok) ++failures;
    };

    tunex::CorrectionRegionDetector::Analysis vowel;
    vowel.voiced = true;
    vowel.pitchConfidence = 0.98f;
    vowel.highFrequencyRatio = 0.10f;
    vowel.transientStrength = 0.05f;
    float wet = 0.0f;
    for (int i = 0; i < 30; ++i) wet = detector.process(vowel, 10.0f, settings);
    check(wet > 0.95f, "stable periodic vowel opens correction");

    auto fricative = vowel;
    fricative.highFrequencyRatio = 0.95f;
    wet = detector.process(fricative, 10.0f, settings);
    check(wet < 0.10f, "high-frequency frame protects consonant");

    detector.reset();
    for (int i = 0; i < 30; ++i) wet = detector.process(vowel, 10.0f, settings);
    auto plosive = vowel;
    plosive.transientStrength = 1.0f;
    wet = detector.process(plosive, 10.0f, settings);
    check(wet < 0.10f, "strong transient quickly returns to dry");

    detector.reset();
    auto unvoiced = vowel;
    unvoiced.voiced = false;
    wet = detector.process(unvoiced, 10.0f, settings);
    check(wet == 0.0f, "unvoiced frame remains dry");

    detector.reset();
    wet = detector.process(vowel, 0.0f, settings);
    check(wet == 0.0f, "invalid frame duration leaves state unchanged");

    detector.reset();
    auto invalid = vowel;
    invalid.pitchConfidence = NAN;
    wet = detector.process(invalid, 10.0f, settings);
    check(wet == 0.0f, "invalid confidence cannot open correction");

    std::printf("\n%d failure(s)\n", failures);
    return failures == 0 ? 0 : 1;
}
