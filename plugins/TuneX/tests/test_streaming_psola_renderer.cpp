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
    float overlapSamples[256]{};
    float overlapWeights[256]{};
    std::uint64_t overlapTags[256]{};
    tunex::PsolaPendingGrainQueue::Event queueStorage[32]{};
    tunex::PsolaPendingGrainQueue::Event eventScratch[64]{};
    std::uint64_t synthesisMarks[64]{};
    std::uint64_t sourceCenters[64]{};
    float sourcePeriods[64]{};
    float grainSamples[257]{};
    float grainWeights[257]{};

    tunex::StreamingPsolaRenderer renderer;
    check(renderer.configure(historyStorage, 512,
                             overlapSamples, overlapWeights, overlapTags, 256,
                             queueStorage, 32, eventScratch,
                             synthesisMarks, sourceCenters, sourcePeriods, 64,
                             grainSamples, grainWeights, 257),
          "configures the complete streaming PSOLA block chain");
    check(renderer.reset(0, 128),
          "sets an explicit output latency and absolute timeline");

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
    float dryA[80];
    float outputA[80]{};
    for (float& sample : dryA) sample = -1.0f;
    check(renderer.readOutputBlock(128, 80, dryA, outputA),
          "reads only the output range known to be safe");
    bool hasWet = false;
    for (float sample : outputA)
        hasWet = hasWet || sample != -1.0f;
    check(hasWet, "overlap-add output contains the rendered grain");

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

    float dryB[40];
    float outputB[40]{};
    for (float& sample : dryB) sample = -1.0f;
    check(renderer.readOutputBlock(208, 40, dryB, outputB),
          "commits the next contiguous output block");

    float inputC[32]{};
    for (int i = 0; i < 32; ++i)
        inputC[i] = std::sin(2.0f * 3.14159265358979323846f *
                             static_cast<float>(192 + i) / 40.0f);
    check(renderer.processInputBlock(inputC, 32, 192, nullptr, 0, 1.0f, stats) &&
          stats.renderedGrains == 1 && renderer.pendingEventCount() == 0,
          "drains the final pending grain when lookahead becomes available");

    float dryC[40];
    float outputC[40]{};
    for (float& sample : dryC) sample = -1.0f;
    check(renderer.readOutputBlock(248, 40, dryC, outputC),
          "commits output after all known grains have been rendered");

    check(!renderer.readOutputBlock(288, 1, dryC, outputC),
          "refuses to commit beyond the latest safe synthesis boundary");

    std::printf("\n%d failure(s)\n", failures);
    return failures == 0 ? 0 : 1;
}
