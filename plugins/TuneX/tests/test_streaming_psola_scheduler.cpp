#include "../src/dsp/StreamingPsolaScheduler.h"

#include <cmath>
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

    tunex::StreamingPsolaScheduler scheduler;
    std::uint64_t output[64]{};
    std::uint64_t sourceCenters[64]{};
    float sourcePeriods[64]{};

    const std::uint64_t unityInput[] = {100, 200, 300, 400};
    auto result = scheduler.process(unityInput, 4, 1.0f, output, 64);
    check(result.valid && result.markCount == 4 &&
          output[0] == 100 && output[1] == 200 &&
          output[2] == 300 && output[3] == 400,
          "unity ratio preserves source landmark positions");

    scheduler.reset();
    result = scheduler.process(unityInput, 4, 1.0f, output, 64,
                               sourceCenters, sourcePeriods);
    check(result.valid && result.markCount == 4 &&
          sourceCenters[1] == 200 && sourcePeriods[1] == 100.0f,
          "optionally maps synthesis events to source grain centers and periods");

    scheduler.reset();
    const std::uint64_t upInput[] = {100, 200, 300};
    result = scheduler.process(upInput, 3, 2.0f, output, 64);
    check(result.valid && result.markCount == 5 &&
          output[0] == 100 && output[1] == 150 &&
          output[2] == 200 && output[3] == 250 && output[4] == 300,
          "2x ratio doubles synthesis landmark density");

    scheduler.reset();
    const std::uint64_t downInput[] = {100, 200, 300, 400, 500};
    result = scheduler.process(downInput, 5, 0.5f, output, 64);
    check(result.valid && result.markCount == 3 &&
          output[0] == 100 && output[1] == 300 && output[2] == 500,
          "0.5x ratio halves synthesis landmark density");

    scheduler.reset();
    const std::uint64_t firstBlock[] = {1000, 1100, 1200};
    result = scheduler.process(firstBlock, 3, 1.0f, output, 64);
    const std::uint64_t secondBlock[] = {1200, 1300, 1400};
    result = scheduler.process(secondBlock, 3, 1.0f, output, 64);
    check(result.valid && result.markCount == 2 &&
          output[0] == 1300 && output[1] == 1400,
          "overlapping block boundary is skipped without duplicating a mark");

    scheduler.reset();
    const std::uint64_t blockA[] = {2000, 2100, 2200};
    const auto a = scheduler.process(blockA, 3, 1.0f, output, 64);
    const std::uint64_t blockB[] = {2200, 2300, 2400};
    const auto b = scheduler.process(blockB, 3, 2.0f, output, 64);
    check(a.valid && b.valid && b.markCount == 4 &&
          output[0] == 2250 && output[1] == 2300 &&
          output[2] == 2350 && output[3] == 2400,
          "pitch-ratio changes preserve phase across processing blocks");

    scheduler.reset();
    const std::uint64_t badOrder[] = {10, 30, 20};
    result = scheduler.process(badOrder, 3, 1.0f, output, 64);
    check(!result.valid && !scheduler.initialized(),
          "non-monotonic source marks are rejected without changing state");

    scheduler.reset();
    result = scheduler.process(unityInput, 4, 0.0f, output, 64);
    check(!result.valid && !scheduler.initialized(),
          "out-of-range pitch ratios are rejected");

    scheduler.reset();
    result = scheduler.process(upInput, 3, 4.0f, output, 2);
    check(!result.valid && !scheduler.initialized(),
          "insufficient output capacity fails safely and resets state");

    scheduler.reset();
    result = scheduler.process(unityInput, 4, 1.0f, output, 64);
    scheduler.reset();
    check(!scheduler.initialized() && scheduler.phase() == 0.0,
          "reset clears the absolute landmark and fractional phase state");

    std::printf("\n%d failure(s)\n", failures);
    return failures == 0 ? 0 : 1;
}
