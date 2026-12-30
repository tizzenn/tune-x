#include "../src/dsp/CorrectionSmoother.h"

#include <cmath>
#include <algorithm>
#include <cstdio>

int main()
{
    int failures = 0;
    auto check = [&failures](bool ok, const char* label)
    {
        std::printf("%s %s\n", ok ? "PASS" : "FAIL", label);
        if (!ok) ++failures;
    };

    tunex::CorrectionSmoother smoother;
    const float first = smoother.process(1000.0f, 10.0f, 100.0f);
    check(first > 0.0f && first < 1000.0f,
          "moves smoothly toward the correction target");

    const float second = smoother.process(1000.0f, 10.0f, 100.0f);
    check(second > first && second < 1000.0f,
          "continues monotonically toward a stable target");

    const float beforeInvalid = smoother.currentCents();
    check(smoother.process(200.0f, 0.0f, 100.0f) == beforeInvalid,
          "ignores a zero-duration frame");
    check(smoother.process(200.0f, 10.0f, -1.0f) == beforeInvalid,
          "ignores an invalid time constant");

    check(smoother.process(250.0f, 10.0f, 0.0f) == 250.0f,
          "zero time constant applies the target immediately");

    // A one-pole reaches 1-exp(-2.3) ~= 90% after 2.3 time constants.
    // Different host block durations must produce the same elapsed-time response.
    const auto responseAfter = [](const float* frameDurations, int count,
                                  float totalMs, float tauMs)
    {
        tunex::CorrectionSmoother response;
        response.reset();
        float elapsed = 0.0f;
        int index = 0;
        while (elapsed < totalMs - 1.0e-5f)
        {
            const float duration = std::min(frameDurations[index % count],
                                            totalMs - elapsed);
            response.process(1000.0f, duration, tauMs);
            elapsed += duration;
            ++index;
        }
        return response.currentCents() / 1000.0f;
    };
    const float framesA[] = {5.0f};
    const float framesB[] = {11.6f};
    const float framesC[] = {3.0f, 17.0f, 7.5f, 12.0f};
    const float elapsed = 2.3f * 42.0f;
    const float expected90 = 1.0f - std::exp(-2.3f);
    const float responseA = responseAfter(framesA, 1, elapsed, 42.0f);
    const float responseB = responseAfter(framesB, 1, elapsed, 42.0f);
    const float responseC = responseAfter(framesC, 4, elapsed, 42.0f);
    check(std::fabs(responseA - expected90) < 0.001f &&
              std::fabs(responseB - expected90) < 0.001f &&
              std::fabs(responseC - expected90) < 0.001f,
          "reaches the expected 90% response independent of block duration");

    smoother.reset(-35.0f);
    check(smoother.currentCents() == -35.0f,
          "reset restores a requested initial offset");

    smoother.reset();
    check(smoother.process(100.0f, 10.0f, 100.0f) > 0.0f,
          "reset without an offset returns to neutral");

    std::printf("\n%d failure(s)\n", failures);
    return failures == 0 ? 0 : 1;
}
