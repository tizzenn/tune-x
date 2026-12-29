#include "../src/dsp/CorrectionSmoother.h"

#include <cmath>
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

    smoother.reset(-35.0f);
    check(smoother.currentCents() == -35.0f,
          "reset restores a requested initial offset");

    smoother.reset();
    check(smoother.process(100.0f, 10.0f, 100.0f) > 0.0f,
          "reset without an offset returns to neutral");

    std::printf("\n%d failure(s)\n", failures);
    return failures == 0 ? 0 : 1;
}
