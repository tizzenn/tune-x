#include "../src/dsp/StreamingPsolaRenderer.h"

#include <cstdio>
#include <cstdint>
#include <cmath>

int main()
{
    int failures = 0;
    const auto check = [&failures](bool ok, const char* label)
    {
        std::printf("%s %s\n", ok ? "PASS" : "FAIL", label);
        if (!ok) ++failures;
    };

    float historyStorage[512]{};
    // The 2x case schedules twice as many grains; keep enough ring horizon
    // for the full grain tail without forcing an artificial renderer failure.
    float overlapSamples[512]{};
    float overlapWeights[512]{};
    std::uint64_t overlapTags[512]{};
    tunex::PsolaPendingGrainQueue::Event queueStorage[32]{};
    tunex::PsolaPendingGrainQueue::Event eventScratch[64]{};
    std::uint64_t synthesisMarks[64]{};
    std::uint64_t sourceCenters[64]{};
    float sourcePeriods[64]{};
    float eventPitchRatios[64]{};
    float grainSamples[257]{};
    float grainWeights[257]{};

    tunex::StreamingPsolaRenderer renderer;
    check(renderer.configure(historyStorage, 512,
                             overlapSamples, overlapWeights, overlapTags, 512,
                             queueStorage, 32, eventScratch,
                             synthesisMarks, sourceCenters, sourcePeriods,
                             eventPitchRatios, 64,
                             grainSamples, grainWeights, 257),
          "configures the complete streaming PSOLA block chain");
    check(renderer.reset(0, 128),
          "starts the output ring at host time and applies latency to wet events");

    float inputA[128]{};
    for (int i = 0; i < 128; ++i)
        inputA[i] = std::sin(2.0f * 3.14159265358979323846f *
                             static_cast<float>(i) / 40.0f);
    const std::uint64_t marksA[] = {40, 80, 120};
    tunex::StreamingPsolaRenderer::Stats stats;
    check(renderer.processInputBlock(inputA, 128, 0, marksA, 3, 1.0f, stats) &&
          stats.renderedGrains == 1 && renderer.pendingEventCount() == 1,
          "schedules, queues and renders only grains with available lookahead");

    std::uint64_t safeEnd = 0;
    check(renderer.safeOutputEndExclusive(safeEnd) && safeEnd == 208,
          "holds output at the earliest pending grain boundary");

    float dry[80];
    float output[80]{};
    for (float& sample : dry) sample = -1.0f;
    check(renderer.readOutputBlock(0, 80, dry, output) &&
          renderer.readOutputBlock(80, 80, dry, output),
          "commits initial host-time output blocks in sequence");

    float inputB[64]{};
    for (int i = 0; i < 64; ++i)
        inputB[i] = std::sin(2.0f * 3.14159265358979323846f *
                             static_cast<float>(128 + i) / 40.0f);
    const std::uint64_t marksB[] = {160};
    check(renderer.processInputBlock(inputB, 64, 128, marksB, 1, 1.0f, stats) &&
          stats.renderedGrains == 1,
          "renders the queued grain after its future source samples arrive");
    check(renderer.safeOutputEndExclusive(safeEnd) && safeEnd == 248,
          "advances the safe boundary without crossing the next pending grain");

    float wetSegment[48]{};
    for (float& sample : dry) sample = -1.0f;
    check(renderer.readOutputBlock(160, 48, dry, wetSegment),
          "commits the first latency-shifted PSOLA grain segment");
    bool hasWet = false;
    for (float sample : wetSegment)
        hasWet = hasWet || sample != -1.0f;
    check(hasWet, "overlap-add output contains the rendered grain at host output time");

    float tailSegment[40]{};
    check(renderer.readOutputBlock(208, 40, dry, tailSegment),
          "commits the remaining samples of the first rendered grain");

    float inputC[32]{};
    for (int i = 0; i < 32; ++i)
        inputC[i] = std::sin(2.0f * 3.14159265358979323846f *
                             static_cast<float>(192 + i) / 40.0f);
    check(renderer.processInputBlock(inputC, 32, 192, nullptr, 0, 1.0f, stats) &&
          stats.renderedGrains == 1 && renderer.pendingEventCount() == 0,
          "drains the final pending grain when lookahead becomes available");
    check(renderer.safeOutputEndExclusive(safeEnd) && safeEnd == 288,
          "exposes the next safe host-time output boundary");

    float finalSegment[40]{};
    check(renderer.readOutputBlock(248, 40, dry, finalSegment),
          "commits output after all known grains have been rendered");
    check(!renderer.readOutputBlock(288, 1, dry, output),
          "refuses to commit beyond the latest safe synthesis boundary");

    // Exercise the same block chain with a 2x ratio on a 200 Hz source
    // (40 samples per cycle at 8 kHz). The rendered region should approach
    // 400 Hz, or about 20 samples per cycle.
    check(renderer.reset(0, 256),
          "resets the renderer for a 2x pitch-shift signal test");

    const auto fillTone = [](float* destination, int count, int first)
    {
        for (int i = 0; i < count; ++i)
            destination[i] = std::sin(2.0f * 3.14159265358979323846f *
                                      static_cast<float>(first + i) / 40.0f);
    };

    float toneBlock[80]{};
    const std::uint64_t toneMarks0[] = {40};
    fillTone(toneBlock, 80, 0);
    check(renderer.processInputBlock(toneBlock, 80, 0, toneMarks0, 1, 2.0f, stats),
          "seeds the 2x streaming pitch-shift timeline");
    float dryTone[80];
    float toneOutput[80]{};
    for (float& sample : dryTone) sample = -2.0f;
    check(renderer.safeOutputEndExclusive(safeEnd) && safeEnd == 80 &&
          renderer.readOutputBlock(0, 80, dryTone, toneOutput),
          "commits dry startup samples while waiting for the first synthesis event");

    const std::uint64_t toneMarks1[] = {80, 120};
    fillTone(toneBlock, 80, 80);
    check(renderer.processInputBlock(toneBlock, 80, 80, toneMarks1, 2, 2.0f, stats),
          "renders the first 2x synthesis events");
    check(renderer.safeOutputEndExclusive(safeEnd) && safeEnd == 376,
          "commits all 2x grains once their complete source windows are available");
    float renderedTonePre[80]{};
    check(renderer.readOutputBlock(80, 80, dryTone, toneOutput) &&
          renderer.readOutputBlock(160, 80, dryTone, toneOutput) &&
          renderer.readOutputBlock(240, 80, dryTone, renderedTonePre),
          "commits consecutive host-time blocks up to the safe 2x boundary");

    const std::uint64_t toneMarks2[] = {160, 200};
    fillTone(toneBlock, 80, 160);
    check(renderer.processInputBlock(toneBlock, 80, 160, toneMarks2, 2, 2.0f, stats),
          "continues 2x synthesis across the next input block");
    check(renderer.safeOutputEndExclusive(safeEnd) && safeEnd == 456,
          "advances the 2x output boundary after the next grain lookahead");

    float renderedToneA[80]{};
    check(renderer.readOutputBlock(320, 80, dryTone, renderedToneA),
          "reads the first continuous 2x pitch-shifted segment");

    const std::uint64_t toneMarks3[] = {240, 280};
    fillTone(toneBlock, 80, 240);
    check(renderer.processInputBlock(toneBlock, 80, 240, toneMarks3, 2, 2.0f, stats),
          "maintains pitch-shift scheduling through another block");
    check(renderer.safeOutputEndExclusive(safeEnd) && safeEnd == 536,
          "advances the 2x output boundary after all earlier grains are ready");

    float renderedToneB[80]{};
    float renderedToneC[16]{};
    check(renderer.readOutputBlock(400, 80, dryTone, renderedToneB) &&
          renderer.readOutputBlock(480, 16, dryTone, renderedToneC),
          "reads the remaining consecutive 2x pitch-shifted output blocks");

    int positiveCrossings = 0;
    float previous = renderedTonePre[0];
    const auto countCrossing = [&positiveCrossings, &previous](float value)
    {
        if (previous <= 0.0f && value > 0.0f)
            ++positiveCrossings;
        previous = value;
    };
    for (float sample : renderedTonePre) countCrossing(sample);
    for (float sample : renderedToneA) countCrossing(sample);
    for (float sample : renderedToneB) countCrossing(sample);
    for (float sample : renderedToneC) countCrossing(sample);
    std::printf("2x positive crossings: %d\\n", positiveCrossings);
    check(positiveCrossings >= 8 && positiveCrossings <= 12,
          "2x output contains approximately twice the source cycle rate");

    check(renderer.reset(0, 128),
          "resets renderer before pitch-tracking gap test");
    check(renderer.processInputBlock(inputA, 128, 0, marksA, 3, 1.0f, stats) &&
              renderer.pendingEventCount() > 0,
          "creates pending grains before a simulated unvoiced gap");
    renderer.resetPitchTracking();
    check(renderer.pendingEventCount() == 0 &&
              renderer.nextOutputSample() == 0 &&
              renderer.safeOutputEndExclusive(safeEnd) && safeEnd == 128,
          "pitch-tracking reset flushes stale grains but preserves host output timeline");
    check(renderer.processInputBlock(inputB, 64, 128, marksB, 1, 1.0f, stats),
          "resumes input history after pitch-tracking-only reset");

    // Exercise renderer wiring for per-event ratios with a fresh timeline.    // Exercise renderer wiring for per-event ratios with a fresh timeline.
    check(renderer.reset(0, 128),
          "resets renderer for per-event ratio scheduling");
    float varyingInput[128]{};
    for (int i = 0; i < 128; ++i)
        varyingInput[i] = std::sin(2.0f * 3.14159265358979323846f *
                                   static_cast<float>(i) / 40.0f);
    const std::uint64_t varyingSourceMarks[] = {40, 80, 120};
    const float varyingPitchRatios[] = {1.0f, 2.0f, 0.5f};
    check(renderer.processInputBlockWithRatios(
              varyingInput, 128, 0, varyingSourceMarks,
              varyingPitchRatios, 3, stats) &&
          stats.scheduledEvents > 0,
          "passes per-mark pitch ratios through the renderer event queue");

    // A grain that cannot fit the configured synthesis buffer must fail the
    // renderer block instead of being silently omitted from the wet stream.
    float smallHistory[512]{};
    float smallOverlap[256]{};
    float smallWeights[256]{};
    std::uint64_t smallTags[256]{};
    tunex::PsolaPendingGrainQueue::Event smallQueue[32]{};
    tunex::PsolaPendingGrainQueue::Event smallScratch[64]{};
    std::uint64_t smallSynthesis[64]{};
    std::uint64_t smallCenters[64]{};
    float smallPeriods[64]{};
    float smallRatios[64]{};
    float tinyGrain[3]{};
    float tinyWindow[3]{};
    tunex::StreamingPsolaRenderer constrainedRenderer;
    const bool constrainedReady = constrainedRenderer.configure(
        smallHistory, 512, smallOverlap, smallWeights, smallTags, 256,
        smallQueue, 32, smallScratch, smallSynthesis, smallCenters,
        smallPeriods, smallRatios, 64, tinyGrain, tinyWindow, 3) &&
        constrainedRenderer.reset(0, 0);
    check(constrainedReady, "configures a deliberately undersized PSOLA grain buffer");
    if (constrainedReady)
    {
        float constrainedInput[128]{};
        fillTone(constrainedInput, 128, 0);
        const std::uint64_t constrainedMarks[] = {40, 80, 120};
        const bool constrainedResult = constrainedRenderer.processInputBlock(
            constrainedInput, 128, 0, constrainedMarks, 3, 1.0f, stats);
        check(!constrainedResult && stats.droppedGrains > 0,
              "fails a block rather than silently dropping an unrenderable wet grain");
    }

    std::printf("\n%d failure(s)\n", failures);
    return failures == 0 ? 0 : 1;
}
