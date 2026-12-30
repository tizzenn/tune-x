#include "../src/dsp/VocalCorrectionAnalysisDriver.h"
#include "../src/dsp/DetectionProfile.h"
#include "../src/dsp/VocalRange.h"

#include <cmath>
#include <cstdio>
#include <cstdint>

namespace
{
constexpr float kPi = 3.14159265358979323846f;
constexpr float kRate = 44100.0f;

void fill(float* block, int count, std::uint64_t first, bool voiced)
{
    for (int i = 0; i < count; ++i)
    {
        const double phase = 2.0 * static_cast<double>(kPi) * 220.0 *
            static_cast<double>(first + static_cast<std::uint64_t>(i)) /
            static_cast<double>(kRate);
        block[i] = voiced
            ? 0.65f * static_cast<float>(std::sin(phase)) +
              0.2f * static_cast<float>(std::sin(2.0 * phase)) +
              0.1f * static_cast<float>(std::sin(3.0 * phase))
            : 0.0f;
    }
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

    std::uint64_t controlSamples[32]{};
    float controlRatios[32]{};
    float controlWet[32]{};
    tunex::VocalCorrectionAnalysisDriver driver;
    tunex::VocalCorrectionAnalysisDriver::Settings settings;
    check(tunex::detectionPercentForProfile(0) == 65.0f &&
              tunex::detectionPercentForProfile(1) == 50.0f &&
              tunex::detectionPercentForProfile(2) == 35.0f &&
              tunex::detectionPercentForProfile(3) == 20.0f &&
              tunex::detectionPercentForProfile(4) == 85.0f,
          "maps named detection profiles to documented TUNE-X starting points");
    check(tunex::detectionPercentForProfile(-1) == 50.0f &&
              tunex::detectionPercentForProfile(5) == 50.0f,
          "falls back to Default for invalid detection profile indices");
    check(std::fabs(tunex::yinThresholdForDetectionPercent(0) - 0.08f) < 1.0e-6f &&
              std::fabs(tunex::yinThresholdForDetectionPercent(100) - 0.25f) < 1.0e-6f &&
              std::fabs(tunex::minPitchConfidenceForDetectionPercent(0) - 0.72f) < 1.0e-6f &&
              std::fabs(tunex::minPitchConfidenceForDetectionPercent(100) - 0.54f) < 1.0e-6f,
          "maps Detection consistently to YIN threshold and voiced-region confidence");

    const auto veryLow = tunex::vocalRangeForIndex(0);
    const auto low = tunex::vocalRangeForIndex(1);
    const auto mid = tunex::vocalRangeForIndex(2);
    const auto midHigh = tunex::vocalRangeForIndex(3);
    const auto veryHigh = tunex::vocalRangeForIndex(4);
    check(veryLow.minFrequencyHz == 60.0f && veryLow.maxFrequencyHz == 180.0f &&
              low.minFrequencyHz == 60.0f && low.maxFrequencyHz == 300.0f &&
              mid.minFrequencyHz == 80.0f && mid.maxFrequencyHz == 500.0f &&
              midHigh.minFrequencyHz == 120.0f && midHigh.maxFrequencyHz == 800.0f &&
              veryHigh.minFrequencyHz == 180.0f && veryHigh.maxFrequencyHz == 1200.0f,
          "maps all five vocal range choices to their documented TUNE-X analysis windows");
    check(tunex::vocalRangeForIndex(-1).minFrequencyHz == mid.minFrequencyHz &&
              tunex::vocalRangeForIndex(5).maxFrequencyHz == mid.maxFrequencyHz,
          "falls back to Mid for invalid vocal range indices");

    check(driver.configure(controlSamples, controlRatios, controlWet, 32,
                           settings),
          "configures fixed-memory block analysis driver");
    check(driver.reset(0), "initializes absolute input sample tracking");

    float block[256]{};
    std::uint64_t marks[256]{};
    auto invalidDetection = settings;
    invalidDetection.detectionPercent = 101.0f;
    fill(block, 256, 0, true);
    const auto rejectedDetection = driver.processBlock(
        block, 256, 0, kRate, invalidDetection, marks, 256);
    check(!rejectedDetection.valid,
          "rejects out-of-range detection sensitivity without advancing the stream");
    int totalMarks = 0;
    int totalFrames = 0;
    bool ordered = true;
    std::uint64_t lastMark = 0;

    for (int blockIndex = 0; blockIndex < 22; ++blockIndex)
    {
        const std::uint64_t first = static_cast<std::uint64_t>(blockIndex * 256);
        fill(block, 256, first, true);
        const auto result = driver.processBlock(
            block, 256, first, kRate, settings, marks, 256);
        check(result.valid && !result.markOverflow,
              "processes contiguous mono audio without allocation or overflow");
        totalFrames += result.analysisFrames;
        for (int i = 0; i < result.markCount; ++i)
        {
            ordered = ordered && (totalMarks == 0 || marks[i] > lastMark);
            lastMark = marks[i];
            ++totalMarks;
        }
    }

    check(totalFrames >= 8 && driver.timeline().size() >= 8,
          "runs YIN, feature alignment and synchronized controls at each analysis hop");
    check(totalMarks > 0 && ordered,
          "emits a strictly increasing absolute pitch-mark stream across host blocks");

    tunex::PitchRatioTimeline::Control control;
    check(driver.timeline().query(4u * 512u + 1023u, control),
          "exposes source-time pitch and region controls for the renderer");

    for (int blockIndex = 22; blockIndex < 30; ++blockIndex)
    {
        const std::uint64_t first = static_cast<std::uint64_t>(blockIndex * 256);
        fill(block, 256, first, false);
        const auto result = driver.processBlock(
            block, 256, first, kRate, settings, marks, 256);
        check(result.valid, "continues analysis through unvoiced audio");
        if (result.requiresRendererReset)
            break;
    }

    const bool resetOk = driver.reset(9000);
    check(resetOk, "resets analysis after an absolute timeline discontinuity");
    int restartedFrames = 0;
    for (int blockIndex = 0; blockIndex < 10; ++blockIndex)
    {
        const std::uint64_t first = 9000u +
            static_cast<std::uint64_t>(blockIndex * 256);
        fill(block, 256, first, true);
        const auto result = driver.processBlock(
            block, 256, first, kRate, settings, marks, 256);
        check(result.valid, "continues analysis from a non-zero absolute origin");
        restartedFrames += result.analysisFrames;
    }
    check(restartedFrames >= 2 && driver.timeline().size() >= 2 &&
              driver.timeline().query(10023, control),
          "offsets window and feature timestamps after a non-zero stream reset");

    std::printf("\n%d failure(s)\n", failures);
    return failures == 0 ? 0 : 1;
}
