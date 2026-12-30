#include "../src/dsp/VocalCorrectionMixCoordinator.h"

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
              timeline.push(100, 1.1f, 0.0f) &&
              timeline.push(200, 1.1f, 1.0f) &&
              timeline.push(300, 1.1f, 0.0f),
          "configures wet permission history for absolute output samples");

    float wetScratch[128]{};
    tunex::VocalCorrectionMixCoordinator coordinator;
    check(coordinator.configure(wetScratch, 128),
          "configures caller-owned per-sample wet scratch");

    float dry[128];
    float corrected[128];
    float output[128]{};
    for (int i = 0; i < 128; ++i)
    {
        dry[i] = 0.25f;
        corrected[i] = 0.75f;
    }

    tunex::CorrectionMixStage::Settings settings;
    settings.userMix = 1.0f;
    settings.outputGain = 1.0f;
    settings.smoothingMs = 0.0f;

    bool complete = coordinator.process(timeline, 150, dry, corrected,
                                         output, 101, 48000.0f, settings);
    check(complete && wetScratch[0] == 0.5f && wetScratch[50] == 1.0f &&
              std::fabs(wetScratch[100] - 0.5f) < 1.0e-5f,
          "builds a per-sample consonant-protection envelope");

    check(std::fabs(output[0] - 0.5f) < 1.0e-5f &&
              std::fabs(output[50] - 0.75f) < 1.0e-5f &&
              std::fabs(output[100] - 0.5f) < 1.0e-5f,
          "mixes dry and corrected audio according to the synchronized envelope");

    coordinator.reset();
    complete = coordinator.process(timeline, 50, dry, corrected,
                                    output, 64, 48000.0f, settings);
    check(!complete && wetScratch[0] == 0.0f &&
              wetScratch[49] == 0.0f && wetScratch[51] > 0.0f &&
              std::fabs(output[0] - dry[0]) < 1.0e-5f,
          "missing timeline coverage fails safely to dry");

    // Unity ratio must be transparent even when the region detector
    // permits wet processing: the PSOLA renderer must not reshape a voice
    // that requires no pitch movement.
    std::uint64_t unitySamples[2]{100, 200};
    float unityRatios[2]{1.0f, 1.0f};
    float unityWet[2]{1.0f, 1.0f};
    tunex::PitchRatioTimeline unityTimeline;
    const bool unityConfigured =
        unityTimeline.configure(unitySamples, unityRatios, unityWet, 2) &&
        unityTimeline.push(100, 1.0f, 1.0f) &&
        unityTimeline.push(200, 1.0f, 1.0f);
    check(unityConfigured, "configures unity-ratio control history");

    tunex::PitchRatioTimeline::Control unityControl;
    check(unityConfigured && unityTimeline.query(120, unityControl) &&
              std::fabs(unityControl.pitchRatio - 1.0f) < 1.0e-7f &&
              std::fabs(unityControl.regionWet - 1.0f) < 1.0e-7f,
          "unity timeline interpolates the expected ratio and wet permission");

    coordinator.reset();
    complete = coordinator.process(unityTimeline, 120, dry, corrected,
                                   output, 32, 48000.0f, settings);
    check(complete, "unity-ratio coordinator has complete timeline coverage");
    check(wetScratch[0] == 0.0f && wetScratch[31] == 0.0f,
          "unity-ratio coordinator suppresses the complete wet envelope");
    check(std::fabs(output[0] - dry[0]) < 1.0e-5f &&
              std::fabs(output[31] - dry[31]) < 1.0e-5f,
          "unity-ratio output remains bit-transparent to the dry path");

    settings.bypass = true;
    complete = coordinator.process(timeline, 150, dry, corrected,
                                   output, 64, 48000.0f, settings);
    check(complete && std::fabs(output[20] - dry[20]) < 1.0e-5f,
          "bypass remains dry regardless of stored wet permission");

    std::printf("\n%d failure(s)\n", failures);
    return failures == 0 ? 0 : 1;
}
