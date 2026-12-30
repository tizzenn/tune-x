#include "../src/dsp/FormantTracker.h"
#include <cmath>
#include <cstdio>

namespace
{
tunex::FormantEnvelopeAnalyzer::Result frame(
    std::uint64_t sample, float f1, float f2, float f3, float confidence = 0.9f)
{
    tunex::FormantEnvelopeAnalyzer::Result result;
    result.valid = true;
    result.centerSample = sample;
    result.formantCount = 3;
    const float frequencies[3] = {f1, f2, f3};
    for (int i = 0; i < 3; ++i)
        result.formants[i] = {frequencies[i], 120.0f, 8.0f, confidence};
    return result;
}
}

int main()
{
    int failures = 0;
    const auto check = [&failures](bool ok, const char* label)
    {
        std::printf("%s %s\n", ok ? "PASS" : "FAIL", label);
        if (!ok) ++failures;
    };

    tunex::FormantTracker tracker;
    check(tracker.configure(48000.0f), "accepts the analyzer's validated sample-rate ceiling");
    auto current = tracker.process(frame(0, 700.0f, 1300.0f, 2700.0f));
    check(current.formantCount == 3, "initializes three independent resonance tracks");

    for (int i = 1; i <= 20; ++i)
    {
        const float jitter = (i % 2 == 0) ? 18.0f : -18.0f;
        current = tracker.process(frame(static_cast<std::uint64_t>(i) * 480,
                                        700.0f + jitter, 1300.0f - jitter,
                                        2700.0f + jitter));
    }
    check(current.formantCount == 3 &&
          std::fabs(current.formants[0].frequencyHz - 700.0f) < 35.0f &&
          std::fabs(current.formants[1].frequencyHz - 1300.0f) < 35.0f,
          "smooths frame-to-frame resonance jitter without losing tracks");

    current = tracker.process(frame(21u * 480u, 820.0f, 1550.0f, 3100.0f));
    check(current.formantCount == 3 &&
          current.formants[0].frequencyHz > 700.0f &&
          current.formants[1].frequencyHz > 1300.0f,
          "follows a distinct vowel transition without abrupt track reassignment");

    tunex::FormantEnvelopeAnalyzer::Result dropout;
    dropout.centerSample = 22u * 480u;
    current = tracker.process(dropout);
    check(current.formantCount == 3,
          "holds tracks briefly through a single analysis dropout");
    dropout.centerSample = 30u * 480u;
    current = tracker.process(dropout);
    check(current.formantCount == 0,
          "releases stale tracks after the bounded 80 ms gap");

    current = tracker.process(frame(31u * 480u, 820.0f, 1550.0f, 3100.0f));
    check(current.formantCount == 3,
          "reacquires resonance tracks after a long source-time discontinuity");
    current = tracker.process(frame(100u, 820.0f, 1550.0f, 3100.0f));
    check(current.formantCount == 3 &&
          std::fabs(current.formants[0].frequencyHz - 820.0f) < 1.0f,
          "resets temporal state when source timestamps move backwards");

    auto malformed = frame(31u * 480u, 700.0f, 1300.0f, 2700.0f);
    malformed.formants[0].frequencyHz = 7000.0f;
    malformed.formants[1].confidence = 1.5f;
    malformed.formants[2].bandwidthHz = -10.0f;
    current = tracker.process(malformed);
    check(current.formantCount == 0,
          "rejects out-of-band and malformed resonance candidates");

    check(!tracker.configure(96000.0f),
          "rejects rates outside the currently validated analyzer range");
    check(tracker.process(frame(30000, 700.0f, 1300.0f, 2700.0f)).formantCount == 0,
          "does not emit tracks while unconfigured");
    std::printf("\n%d failure(s)\n", failures);
    return failures == 0 ? 0 : 1;
}
