#include "../src/dsp/PsolaAudioHistory.h"
#include "../src/dsp/PsolaGrainGenerator.h"

#include <cmath>
#include <cstdio>

int main()
{
    int failures = 0;
    const auto check = [&failures](bool ok, const char* label)
    {
        std::printf("%s %s\n", ok ? "PASS" : "FAIL", label);
        if (!ok) ++failures;
    };

    float historyStorage[512]{};
    tunex::PsolaAudioHistory history;
    check(history.configure(historyStorage, 512),
          "configures source history for grain generation");

    float source[400]{};
    for (int i = 0; i < 400; ++i)
        source[i] = static_cast<float>(i);
    check(history.write(source, 400, 0),
          "loads a source segment with absolute sample positions");

    float weighted[257]{};
    float weights[257]{};
    tunex::PsolaGrainGenerator generator;

    auto result = generator.generate(history, 200, 40.0f, 2.0f,
                                     weighted, weights, 257);
    check(result.valid && result.sampleCount == 41 &&
          result.halfWidth == 20,
          "keeps at least one full source cycle in a 2x pitch grain");

    const int center = result.halfWidth;
    check(std::fabs(weights[center] - 1.0f) < 1.0e-6f &&
          std::fabs(weighted[center] / weights[center] - 200.0f) < 1.0e-4f,
          "grain center preserves the selected source landmark");

    const int offset = 5;
    check(weights[center + offset] > 0.0f &&
          std::fabs(weighted[center + offset] / weights[center + offset] -
                    205.0f) < 1.0e-4f,
          "grain preserves the original waveform samples instead of resampling them");

    result = generator.generate(history, 200, 40.0f, 4.0f,
                                weighted, weights, 257);
    check(result.valid && result.sampleCount == 41 &&
          result.halfWidth == 20,
          "retains one complete source cycle even at the maximum upward ratio");

    result = generator.generate(history, 200, 40.0f, 0.5f,
                                weighted, weights, 257);
    check(result.valid && result.sampleCount == 161 &&
          result.halfWidth == 80,
          "creates a lower-pitch grain with a wider synthesis window");

    result = generator.generate(history, 19, 40.0f, 2.0f,
                                weighted, weights, 257);
    check(!result.valid,
          "rejects a grain whose left source history is unavailable");

    result = generator.generate(history, 390, 40.0f, 2.0f,
                                weighted, weights, 257);
    check(!result.valid,
          "rejects a grain before its right-hand lookahead has arrived");

    result = generator.generate(history, 200, 40.0f, 2.0f,
                                weighted, weights, 40);
    check(!result.valid, "rejects insufficient caller grain capacity");

    result = generator.generate(history, 200, 40.0f, 0.0f,
                                weighted, weights, 257);
    check(!result.valid, "rejects invalid pitch ratio");

    std::printf("\n%d failure(s)\n", failures);
    return failures == 0 ? 0 : 1;
}
