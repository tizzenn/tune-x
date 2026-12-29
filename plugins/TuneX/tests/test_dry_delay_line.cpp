#include "../src/dsp/DryDelayLine.h"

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

    tunex::DryDelayLine line;
    float storage[4] = {};
    check(line.configure(storage, 4, 3), "configure fixed delay");
    const float input[] = {1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f};
    float output[6] = {};
    line.process(input, output, 2);
    line.process(input + 2, output + 2, 4);
    check(std::fabs(output[0]) < 1.0e-6f &&
          std::fabs(output[1]) < 1.0e-6f &&
          std::fabs(output[2]) < 1.0e-6f &&
          std::fabs(output[3] - 1.0f) < 1.0e-6f,
          "impulse is delayed by exact sample count across blocks");

    line.reset();
    const float next[] = {0.25f, 0.5f, 0.75f, 1.0f};
    float inPlace[] = {0.25f, 0.5f, 0.75f, 1.0f};
    line.process(next, output, 4);
    check(std::fabs(output[3] - 0.25f) < 1.0e-6f,
          "reset clears delay history");

    check(!line.configure(storage, 2, 3), "reject insufficient caller storage");
    check(line.configure(nullptr, 0, 0), "zero delay needs no storage");
    line.process(inPlace, inPlace, 4);
    check(std::fabs(inPlace[0] - 0.25f) < 1.0e-6f &&
          std::fabs(inPlace[3] - 1.0f) < 1.0e-6f,
          "zero delay supports in-place transparent processing");

    std::printf("\n%d failure(s)\n", failures);
    return failures == 0 ? 0 : 1;
}
