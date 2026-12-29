#include "../src/dsp/PsolaOverlapAddBuffer.h"

#include <cmath>
#include <cstdio>
#include <cstdint>
#include <limits>

int main()
{
    int failures = 0;
    const auto check = [&failures](bool ok, const char* label)
    {
        std::printf("%s %s\n", ok ? "PASS" : "FAIL", label);
        if (!ok) ++failures;
    };

    float sums[16]{};
    float weights[16]{};
    std::uint64_t tags[16]{};
    tunex::PsolaOverlapAddBuffer buffer;
    check(buffer.configure(sums, weights, tags, 16),
          "configures caller-owned overlap-add arrays");
    buffer.reset(100);

    const float grainA[] = {1.0f, 2.0f, 1.0f};
    const float weightA[] = {0.5f, 1.0f, 0.5f};
    const float grainB[] = {2.0f, 4.0f, 2.0f};
    const float weightB[] = {0.5f, 1.0f, 0.5f};
    check(buffer.addGrain(102, grainA, weightA, 3),
          "adds a windowed grain to the absolute output timeline");
    check(buffer.addGrain(103, grainB, weightB, 3),
          "accumulates an overlapping grain");

    const float dry[] = {9, 9, 9, 9, 9, 9};
    float output[6]{};
    check(buffer.readBlock(100, 6, dry, output),
          "reads and clears a sequential output block");
    check(output[0] == 9.0f && std::fabs(output[2] - (4.0f / 1.5f)) < 1.0e-5f &&
          std::fabs(output[3] - (5.0f / 1.5f)) < 1.0e-5f &&
          std::fabs(output[4] - 4.0f) < 1.0e-5f && output[5] == 9.0f,
          "normalizes overlaps and falls back to dry where no grain contributes");
    check(buffer.nextOutputSample() == 106,
          "advances the output commitment boundary");

    check(!buffer.addGrain(105, grainA, weightA, 3),
          "rejects a grain that would modify already committed samples");
    check(!buffer.readBlock(100, 1, dry, output),
          "rejects non-sequential output reads");

    buffer.reset(200);
    check(!buffer.addGrain(208, grainA, weightA, 3),
          "rejects a grain beyond the fixed pending ring capacity");
    check(!buffer.addGrain(200, grainA, weightA, 2),
          "rejects even-length grain buffers");
    const float invalidWeights[] = {0.5f, -1.0f, 0.5f};
    check(!buffer.addGrain(202, grainA, invalidWeights, 3),
          "rejects invalid window weights before accumulation");

    float zeroFallback[2]{};
    check(buffer.readBlock(200, 2, nullptr, zeroFallback) &&
          zeroFallback[0] == 0.0f && zeroFallback[1] == 0.0f,
          "uses silence when no dry fallback is supplied");

    buffer.reset(std::numeric_limits<std::uint64_t>::max() - 1);
    check(!buffer.readBlock(std::numeric_limits<std::uint64_t>::max() - 1,
                            4, dry, output),
          "rejects output timeline overflow");

    std::printf("\n%d failure(s)\n", failures);
    return failures == 0 ? 0 : 1;
}
