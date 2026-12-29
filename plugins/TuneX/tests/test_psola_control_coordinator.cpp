#include "../src/dsp/PsolaControlCoordinator.h"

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

    float history[512]{};
    float overlapSamples[256]{};
    float overlapWeights[256]{};
    std::uint64_t overlapTags[256]{};
    tunex::PsolaPendingGrainQueue::Event queue[32]{};
    tunex::PsolaPendingGrainQueue::Event eventScratch[32]{};
    std::uint64_t synthesisMarks[32]{};
    std::uint64_t sourceCenters[32]{};
    float sourcePeriods[32]{};
    float eventRatios[32]{};
    float grainSamples[257]{};
    float grainWeights[257]{};

    tunex::StreamingPsolaRenderer renderer;
    check(renderer.configure(history, 512, overlapSamples, overlapWeights,
                             overlapTags, 256, queue, 32, eventScratch,
                             synthesisMarks, sourceCenters, sourcePeriods,
                             eventRatios, 32, grainSamples, grainWeights, 257),
          "configures renderer for timeline-driven event ratios");
    check(renderer.reset(0, 128), "initializes renderer timeline");

    std::uint64_t controlSamples[4]{};
    float controlRatios[4]{};
    float controlWet[4]{};
    tunex::PitchRatioTimeline timeline;
    check(timeline.configure(controlSamples, controlRatios, controlWet, 4) &&
              timeline.push(0, 1.0f, 0.0f) &&
              timeline.push(100, 2.0f, 0.5f) &&
              timeline.push(200, 0.5f, 1.0f),
          "configures absolute pitch and wet control timeline");

    tunex::PitchRatioTimeline::Control controlScratch[8]{};
    float ratioScratch[8]{};
    float wetScratch[8]{};
    tunex::PsolaControlCoordinator coordinator;
    check(coordinator.configure(controlScratch, ratioScratch, wetScratch, 8),
          "configures caller-owned coordinator scratch");

    float input[256]{};
    for (int i = 0; i < 256; ++i)
        input[i] = std::sin(2.0f * 3.14159265358979323846f *
                            static_cast<float>(i) / 40.0f);
    const std::uint64_t marks[] = {40, 80, 180};
    auto result = coordinator.processInputBlock(
        renderer, timeline, input, 256, 0, marks, 3);
    check(result.valid && result.controlsAvailable && result.markCount == 3,
          "queries one control per mark and schedules corrected PSOLA events");

    check(ratioScratch[0] > 1.0f && ratioScratch[1] > 1.0f &&
              ratioScratch[2] < 1.0f &&
              wetScratch[0] > 0.0f && wetScratch[2] > wetScratch[0],
          "passes interpolated pitch and consonant controls to the renderer boundary");

    check(renderer.reset(0, 128),
          "resets renderer for partially available control history");
    const std::uint64_t partlyCoveredMarks[] = {50, 250};
    result = coordinator.processInputBlock(
        renderer, timeline, input, 256, 0, partlyCoveredMarks, 2);
    check(result.valid && !result.controlsAvailable &&
              result.availableControlCount == 1 &&
              ratioScratch[0] > 1.0f && wetScratch[0] > 0.0f &&
              ratioScratch[1] == 1.0f && wetScratch[1] == 0.0f,
          "keeps covered landmark correction while failing only uncovered landmark dry");

    check(renderer.reset(0, 128), "resets renderer for missing control test");
    const std::uint64_t outsideMarks[] = {300, 400};
    result = coordinator.processInputBlock(
        renderer, timeline, input, 128, 0, outsideMarks, 2);
    check(result.valid && !result.controlsAvailable &&
              ratioScratch[0] == 1.0f && ratioScratch[1] == 1.0f &&
              wetScratch[0] == 0.0f && wetScratch[1] == 0.0f,
          "missing timeline history falls back to unity ratio and dry permission");

    std::printf("\n%d failure(s)\n", failures);
    return failures == 0 ? 0 : 1;
}
