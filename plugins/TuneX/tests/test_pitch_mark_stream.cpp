#include "../src/dsp/PitchMarkStream.h"

#include <cstdio>
#include <cstdint>

int main()
{
    int failures = 0;
    const auto check = [&failures](bool ok, const char* label)
    {
        std::printf("%s %s\n", ok ? "PASS" : "FAIL", label);
        if (!ok) ++failures;
    };

    tunex::PitchMarkStream stream;
    check(stream.configure(), "configures pitch mark stream thresholds");

    const std::uint64_t first[] = {100, 300, 500, 700};
    std::uint64_t output[8]{};
    auto result = stream.append(first, 4, 200.0f, 0.98f, 0.9f, true,
                                output, 8);
    check(result.valid && result.markCount == 4 &&
              output[0] == 100 && output[3] == 700,
          "accepts first reliable absolute mark batch");

    const std::uint64_t overlap[] = {500, 700, 900, 1100};
    result = stream.append(overlap, 4, 200.0f, 0.98f, 0.9f, true,
                           output, 8);
    check(result.valid && result.markCount == 2 &&
              output[0] == 900 && output[1] == 1100,
          "removes duplicated marks from overlapping analysis windows");

    result = stream.append(overlap, 4, 200.0f, 0.98f, 0.9f, true,
                           output, 8);
    check(result.valid && result.markCount == 0,
          "fully repeated overlap batch emits no duplicate marks");

    const std::uint64_t nearDuplicate[] = {1102, 1200, 1300, 1500};
    result = stream.append(nearDuplicate, 4, 200.0f, 0.98f, 0.9f, true,
                           output, 8);
    check(result.valid && result.markCount == 2 &&
              output[0] == 1300 && output[1] == 1500,
          "suppresses near-duplicate and half-period landmarks from overlapping windows");

    result = stream.append(overlap, 4, 200.0f, 0.2f, 0.9f, true,
                           output, 8);
    check(result.valid && result.requiresReset && !stream.initialized(),
          "low pitch confidence clears the mark timeline");

    result = stream.append(first, 4, 200.0f, 0.98f, 0.9f, true,
                           output, 8);
    check(result.valid && result.markCount == 4,
          "restarts cleanly after confidence returns");

    const std::uint64_t gap[] = {2000, 2200};
    result = stream.append(gap, 2, 200.0f, 0.98f, 0.9f, true,
                           output, 8);
    check(result.valid && result.requiresReset && !stream.initialized(),
          "large discontinuity requests a renderer reset");

    result = stream.append(nullptr, 0, 0.0f, 0.0f, 0.0f, false,
                           nullptr, 0);
    check(result.valid && result.requiresReset && !stream.initialized(),
          "unvoiced analysis flushes stale pitch landmarks");

    result = stream.append(first, 4, 200.0f, 0.98f, 0.9f, true,
                           output, 2);
    check(!result.valid && !stream.initialized(),
          "insufficient output capacity does not partially advance state");

    const std::uint64_t unordered[] = {100, 300, 250};
    result = stream.append(unordered, 3, 200.0f, 0.98f, 0.9f, true,
                           output, 8);
    check(!result.valid, "rejects unordered source landmarks");

    check(!stream.configure(1.2f, 0.2f, 2.5f),
          "rejects invalid confidence configuration");

    std::printf("\n%d failure(s)\n", failures);
    return failures == 0 ? 0 : 1;
}
