#include "../src/dsp/VocalCorrectionAnalysisPipeline.h"
#include "../src/dsp/VocalCorrectionBlockPipeline.h"

#include <cmath>
#include <cstdio>
#include <cstdint>

namespace
{
constexpr float kPi = 3.14159265358979323846f;
constexpr float kSampleRate = 8000.0f;
constexpr float kInputHz = 210.0f;
constexpr float kTargetHz = 220.0f;
constexpr int kBlock = 512;
constexpr int kWindow = 2048;
constexpr int kTotal = 4608;

float estimatePeak(const float* samples, int count,
                   float sampleRate, float minHz, float maxHz)
{
    double best = -1.0;
    float bestHz = 0.0f;
    for (float hz = minHz; hz <= maxHz; hz += 0.25f)
    {
        double real = 0.0;
        double imaginary = 0.0;
        for (int i = 0; i < count; ++i)
        {
            const double window = 0.5 - 0.5 *
                std::cos(2.0 * static_cast<double>(kPi) * i /
                         static_cast<double>(count - 1));
            const double phase = 2.0 * static_cast<double>(kPi) * hz * i /
                                 static_cast<double>(sampleRate);
            const double value = static_cast<double>(samples[i]) * window;
            real += value * std::cos(phase);
            imaginary -= value * std::sin(phase);
        }
        const double magnitude = real * real + imaginary * imaginary;
        if (magnitude > best)
        {
            best = magnitude;
            bestHz = hz;
        }
    }
    return bestHz;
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

    float source[kTotal]{};
    for (int i = 0; i < kTotal; ++i)
        source[i] = 0.5f * std::sin(2.0f * kPi * kInputHz * i /
                                    kSampleRate);

    std::uint64_t analysisControlSamples[32]{};
    float analysisControlRatios[32]{};
    float analysisControlWet[32]{};
    tunex::VocalCorrectionAnalysisPipeline analysis;
    check(analysis.configure(analysisControlSamples, analysisControlRatios,
                             analysisControlWet, 32),
          "configures analysis pipeline for end-to-end vocal test");

    float history[8192]{};
    float overlapSamples[8192]{};
    float overlapWeights[8192]{};
    std::uint64_t overlapTags[8192]{};
    tunex::PsolaPendingGrainQueue::Event eventQueue[128]{};
    tunex::PsolaPendingGrainQueue::Event eventScratch[128]{};
    std::uint64_t synthesisMarks[128]{};
    std::uint64_t sourceCenters[128]{};
    float sourcePeriods[128]{};
    float eventRatios[128]{};
    float grainSamples[257]{};
    float grainWeights[257]{};
    tunex::PitchRatioTimeline::Control controlScratch[128]{};
    float ratioScratch[128]{};
    float markWetScratch[128]{};
    float dryDelayStorage[2048]{};
    float dryScratch[kBlock]{};
    float correctedScratch[kBlock]{};
    float wetEnvelopeScratch[kBlock]{};

    tunex::VocalCorrectionBlockPipeline audio;
    check(audio.configure(
              history, 8192, overlapSamples, overlapWeights, overlapTags, 8192,
              eventQueue, 128, eventScratch, synthesisMarks, sourceCenters,
              sourcePeriods, eventRatios, 128, grainSamples, grainWeights, 257,
              controlScratch, ratioScratch, markWetScratch, 128,
              dryDelayStorage, 2048, 2048, dryScratch, correctedScratch,
              wetEnvelopeScratch, kBlock),
          "configures latency-aligned streaming PSOLA and final mix");
    check(audio.reset(0), "resets audio path on the absolute source timeline");

    tunex::YinDetector::Result pitch;
    pitch.frequencyHz = kInputHz;
    pitch.confidence = 0.99f;
    pitch.periodicity = 0.99f;
    pitch.voiced = true;

    tunex::CorrectionRegionDetector::Settings regionSettings;
    tunex::PitchCorrectionController::Settings pitchSettings;
    pitchSettings.keyRoot = 0;
    pitchSettings.scale = tunex::ScaleType::Major;
    pitchSettings.strengthPercent = 100.0f;
    pitchSettings.speedPercent = 100.0f;
    pitchSettings.mode = tunex::CorrectionMode::HardTune;
    pitchSettings.humanizePercent = 0.0f;

    tunex::CorrectionFeatureExtractor::Features before;
    before.rms = 0.2f;
    before.highFrequencyRatio = 0.08f;
    before.transientStrength = 0.02f;
    before.timingValid = true;
    auto after = before;

    tunex::CorrectionMixStage::Settings mix;
    mix.userMix = 1.0f;
    mix.outputGain = 1.0f;
    mix.smoothingMs = 0.0f;

    std::uint64_t marks[tunex::PitchMarkGenerator::MaxMarks]{};
    float blockOutput[kBlock]{};
    float correctedRegion[1024]{};
    bool gotFirstWetBlock = false;
    bool gotSecondWetBlock = false;
    int analyzedFrames = 0;

    for (int blockStart = 0; blockStart < kTotal; blockStart += kBlock)
    {
        int markCount = 0;
        if (blockStart >= kWindow)
        {
            const std::uint64_t windowStart =
                static_cast<std::uint64_t>(blockStart - kWindow);
            const std::uint64_t center = windowStart + (kWindow - 1) / 2;
            tunex::AnalysisScheduler::WindowTiming timing;
            timing.startSample = windowStart;
            timing.centerSample = center;
            timing.endSample = windowStart + kWindow - 1;
            timing.sequence = static_cast<std::uint64_t>(analyzedFrames);
            timing.valid = true;

            before.centerSample = center - 256;
            after.centerSample = center + 256;
            before.startSample = before.centerSample - 127;
            before.endSample = before.centerSample + 128;
            after.startSample = after.centerSample - 127;
            after.endSample = after.centerSample + 128;
            before.timingValid = true;
            after.timingValid = true;

            const auto frame = analysis.process(
                source + windowStart, kWindow, kSampleRate, pitch, timing,
                before, after, kBlock * 1000.0f / kSampleRate,
                regionSettings, pitchSettings, marks,
                tunex::PitchMarkGenerator::MaxMarks);
            std::printf("analysis center=%llu marks=%d reset=%d ratio=%.6f wet=%.6f first=%llu last=%llu\\n",
                        static_cast<unsigned long long>(frame.controlSample),
                        frame.markCount, frame.requiresRendererReset ? 1 : 0,
                        frame.pitchRatio, frame.regionWet,
                        static_cast<unsigned long long>(frame.markCount ? marks[0] : 0),
                        static_cast<unsigned long long>(frame.markCount ? marks[frame.markCount - 1] : 0));
            check(frame.valid && frame.controlPushed,
                  "analysis frame produces synchronized pitch and region controls");
            if (!frame.valid)
                break;
            if (frame.requiresRendererReset)
                check(audio.resetRendererAt(blockStart),
                      "resets PSOLA history after an analysis discontinuity");
            markCount = frame.markCount;
            ++analyzedFrames;
        }

        const auto block = audio.processBlock(
            analysis.timeline(), source + blockStart, kBlock,
            static_cast<std::uint64_t>(blockStart),
            markCount > 0 ? marks : nullptr, markCount,
            kSampleRate, mix, blockOutput);
        std::printf("block %d: marks=%d controlValid=%d available=%d events=%d rendered=%d dropped=%d pending=%d/%d sched=%d enq=%d err=%d@%d wet=%d coverage=%d\\n",
                    blockStart, markCount, block.control.valid ? 1 : 0,
                    block.control.availableControlCount,
                    block.control.rendererStats.scheduledEvents,
                    block.control.rendererStats.renderedGrains,
                    block.control.rendererStats.droppedGrains,
                    block.control.rendererStats.pendingBefore,
                    block.control.rendererStats.pendingAfter,
                    block.control.rendererStats.schedulerValid ? 1 : 0,
                    block.control.rendererStats.enqueueSucceeded ? 1 : 0,
                    static_cast<int>(block.control.rendererStats.enqueueError),
                    block.control.rendererStats.enqueueErrorIndex,
                    block.wetSamplesRead,
                    block.controlCoverageComplete ? 1 : 0);
        check(block.valid, "audio block advances without breaking the absolute timeline");

        if (blockStart == 3072)
        {
            gotFirstWetBlock = block.wetSamplesRead > 0 &&
                               block.controlCoverageComplete;
            for (int i = 0; i < kBlock; ++i)
                correctedRegion[i] = blockOutput[i];
        }
        else if (blockStart == 3584)
        {
            gotSecondWetBlock = block.wetSamplesRead > 0 &&
                                block.controlCoverageComplete;
            for (int i = 0; i < kBlock; ++i)
                correctedRegion[kBlock + i] = blockOutput[i];
        }
    }

    check(analyzedFrames == 5,
          "processes successive overlapping analysis windows");
    check(gotFirstWetBlock && gotSecondWetBlock,
          "renders two consecutive fully covered latency-aligned wet blocks");

    const float rawFrequency = estimatePeak(
        source + 1024, 1024, kSampleRate, 190.0f, 240.0f);
    const float correctedFrequency = estimatePeak(
        correctedRegion, 1024, kSampleRate, 190.0f, 240.0f);
    std::printf("end-to-end input peak: %.2f Hz, output peak: %.2f Hz\n",
                rawFrequency, correctedFrequency);
    check(rawFrequency > 207.0f && rawFrequency < 213.0f,
          "synthetic input is centered on 210 Hz");
    check(correctedFrequency > 216.0f && correctedFrequency < 224.0f,
          "full analysis-to-renderer path corrects 210 Hz toward 220 Hz");

    std::printf("\n%d failure(s)\n", failures);
    return failures == 0 ? 0 : 1;
}
