#include "../src/dsp/LatencyAlignedVocalMixStage.h"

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

    std::uint64_t controlSamples[4]{};
    float controlRatios[4]{};
    float controlWet[4]{};
    tunex::PitchRatioTimeline timeline;
    check(timeline.configure(controlSamples, controlRatios, controlWet, 4) &&
              timeline.push(0, 1.1f, 0.0f) &&
              timeline.push(64, 1.1f, 1.0f) &&
              timeline.push(128, 1.1f, 1.0f),
          "configures wet envelope for output-time samples");

    float delayStorage[16]{};
    float dryScratch[64]{};
    float wetScratch[64]{};
    tunex::LatencyAlignedVocalMixStage stage;
    check(stage.configure(delayStorage, 16, 16, dryScratch, wetScratch, 64) &&
              stage.latencySamples() == 16,
          "configures dry path to measured wet latency");

    float input[64];
    float corrected[64];
    float output[64]{};
    for (int i = 0; i < 64; ++i)
    {
        input[i] = static_cast<float>(i + 1);
        corrected[i] = 100.0f + static_cast<float>(i);
    }

    tunex::CorrectionMixStage::Settings settings;
    settings.userMix = 0.0f;
    settings.smoothingMs = 0.0f;
    bool complete = stage.process(timeline, 0, input, corrected, output,
                                  64, 48000.0f, settings);
    check(complete && output[0] == 0.0f && output[15] == 0.0f &&
              output[16] == 1.0f && output[63] == 48.0f,
          "dry path is delayed by exactly the configured latency");

    stage.reset();
    settings.userMix = 1.0f;
    complete = stage.process(timeline, 16, input, corrected, output,
                             64, 48000.0f, settings);
    const float expectedWet = 20.0f / 64.0f;
    const float expectedMix = 5.0f + expectedWet * (120.0f - 5.0f);
    check(complete && std::fabs(output[20] - expectedMix) < 1.0e-4f,
          "wet permission follows the source sample delayed to this output position");

    stage.reset();
    complete = stage.process(timeline, 200, input, nullptr, output,
                              64, 48000.0f, settings);
    check(!complete && output[20] == dryScratch[20],
          "missing corrected block or control coverage falls back to delayed dry");

    std::printf("\n%d failure(s)\n", failures);
    return failures == 0 ? 0 : 1;
}
