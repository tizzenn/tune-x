#include "../src/dsp/TimedFeatureAligner.h"

#include <cmath>
#include <cstdio>

int main()
{
    int failures = 0;
    const auto check = [&failures](bool ok, const char* name)
    {
        std::printf("%s %s\n", ok ? "PASS" : "FAIL", name);
        if (!ok) ++failures;
    };

    tunex::CorrectionFeatureExtractor::Features before;
    before.rms = 0.2f;
    before.highFrequencyRatio = 0.2f;
    before.transientStrength = 0.1f;
    before.centerSample = 767;
    before.timingValid = true;

    tunex::CorrectionFeatureExtractor::Features after;
    after.rms = 0.6f;
    after.highFrequencyRatio = 0.8f;
    after.transientStrength = 0.9f;
    after.centerSample = 1279;
    after.timingValid = true;

    tunex::TimedFeatureAligner aligner;
    tunex::CorrectionFeatureExtractor::Features aligned;
    check(aligner.align(before, after, 1023, aligned),
          "aligns a target between adjacent hop centers");
    check(std::fabs(aligned.rms - 0.4f) < 1.0e-6f &&
          std::fabs(aligned.highFrequencyRatio - 0.5f) < 1.0e-6f,
          "interpolates continuous features at the pitch-window center");
    check(std::fabs(aligned.transientStrength - 0.9f) < 1.0e-6f,
          "preserves the stronger transient for conservative consonant protection");
    check(aligned.timingValid && aligned.centerSample == 1023,
          "marks the aligned feature at the requested sample");

    check(aligner.align(before, after, before.centerSample, aligned),
          "accepts exact lower feature timestamp");
    check(std::fabs(aligned.highFrequencyRatio - before.highFrequencyRatio) < 1.0e-6f,
          "exact timestamp uses the matching feature value");
    check(!aligner.align(before, after, 1500, aligned),
          "rejects extrapolation beyond available feature timestamps");

    after.timingValid = false;
    check(!aligner.align(before, after, 1023, aligned),
          "rejects missing timing metadata");

    std::printf("\n%d failure(s)\n", failures);
    return failures == 0 ? 0 : 1;
}
