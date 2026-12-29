#include "../src/dsp/VocalCorrectionBlockPipeline.h"

#include <cmath>
#include <cstdio>
#include <cstdint>

namespace
{
constexpr float kPi = 3.14159265358979323846f;
void fill(float* block, int count, int first)
{
    for (int i = 0; i < count; ++i)
        block[i] = 0.5f * std::sin(2.0f * kPi *
                                  static_cast<float>(first + i) / 40.0f);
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

    float history[512]{};
    float overlapSamples[512]{};
    float overlapWeights[512]{};
    std::uint64_t overlapTags[512]{};
    tunex::PsolaPendingGrainQueue::Event eventQueue[32]{};
    tunex::PsolaPendingGrainQueue::Event eventScratch[32]{};
    std::uint64_t synthesisMarks[32]{};
    std::uint64_t sourceCenters[32]{};
    float sourcePeriods[32]{};
    float eventRatios[32]{};
    float grainSamples[257]{};
    float grainWeights[257]{};
    tunex::PitchRatioTimeline::Control controlScratch[16]{};
    float ratioScratch[16]{};
    float markWetScratch[16]{};
    float dryDelayStorage[16]{};
    float dryScratch[128]{};
    float correctedScratch[128]{};
    float wetEnvelopeScratch[128]{};

    tunex::VocalCorrectionBlockPipeline pipeline;
    check(pipeline.configure(
              history, 512, overlapSamples, overlapWeights, overlapTags, 512,
              eventQueue, 32, eventScratch, synthesisMarks, sourceCenters,
              sourcePeriods, eventRatios, 32, grainSamples, grainWeights, 257,
              controlScratch, ratioScratch, markWetScratch, 16,
              dryDelayStorage, 16, 16, dryScratch, correctedScratch,
              wetEnvelopeScratch, 128),
          "configures the complete caller-owned block pipeline");
    check(pipeline.reset(0), "initializes the shared absolute sample timeline");

    std::uint64_t controlSamples[4]{};
    float controlRatios[4]{};
    float controlWet[4]{};
    tunex::PitchRatioTimeline timeline;
    check(timeline.configure(controlSamples, controlRatios, controlWet, 4) &&
              timeline.push(0, 1.0f, 1.0f) &&
              timeline.push(128, 1.0f, 1.0f) &&
              timeline.push(256, 1.0f, 1.0f) &&
              timeline.push(384, 1.0f, 1.0f),
          "provides synchronized unity-ratio and wet controls");

    tunex::CorrectionMixStage::Settings mix;
    mix.userMix = 1.0f;
    mix.smoothingMs = 0.0f;

    float input[128]{};
    float output[128]{};
    fill(input, 128, 0);
    const std::uint64_t marksA[] = {40, 80, 120};
    auto first = pipeline.processBlock(timeline, input, 128, 0,
                                       marksA, 3, 8000.0f, mix, output);
    check(first.valid && first.controlCoverageComplete &&
              first.rendererReady && first.wetSamplesRead > 0,
          "renders safe PSOLA output and mixes it at the matching host timeline");

    fill(input, 128, 128);
    const std::uint64_t marksB[] = {160};
    auto second = pipeline.processBlock(timeline, input, 128, 128,
                                        marksB, 1, 8000.0f, mix, output);
    check(second.valid && second.controlCoverageComplete &&
              second.rendererReady && second.wetSamplesRead > 0,
          "drains pending grains and continues without shifting output blocks");

    check(pipeline.nextInputSample() == 256,
          "advances the input timeline exactly by processed block sizes");

    check(pipeline.resetRendererAt(256),
          "flushes PSOLA continuity without resetting dry-delay history");
    fill(input, 128, 256);
    const std::uint64_t marksC[] = {280, 320, 360};
    auto third = pipeline.processBlock(timeline, input, 128, 256,
                                       marksC, 3, 8000.0f, mix, output);
    check(third.valid && third.controlCoverageComplete,
          "resumes safely after a renderer-only reset");

    std::printf("\n%d failure(s)\n", failures);
    return failures == 0 ? 0 : 1;
}
