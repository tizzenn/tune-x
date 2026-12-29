#include "../src/dsp/RealtimeVocalCorrectionEngine.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <vector>

namespace
{
constexpr float kPi = 3.14159265358979323846f;
constexpr float kRate = 44100.0f;
constexpr float kInputHz = 210.0f;

float estimatePeak(const float* samples, int count, float sampleRate,
                   float minHz, float maxHz)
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

    constexpr int blockSize = 256;
    constexpr int totalSamples = 16384;
    {
        std::uint64_t samples[64]{};
        float ratios[64]{};
        float wet[64]{};
        tunex::VocalCorrectionAnalysisDriver driver;
        tunex::VocalCorrectionAnalysisDriver::Settings settings;
        settings.pitch.keyRoot = 9;
        settings.pitch.scale = tunex::ScaleType::Major;
        settings.pitch.strengthPercent = 100.0f;
        settings.pitch.speedPercent = 100.0f;
        settings.pitch.humanizePercent = 0.0f;
        settings.pitch.mode = tunex::CorrectionMode::HardTune;
        driver.configure(samples, ratios, wet, 64, settings);
        driver.reset(0);
        float mono[blockSize]{};
        std::uint64_t marks[256]{};
        for (int first = 0; first < 8192; first += blockSize)
        {
            for (int i = 0; i < blockSize; ++i)
                mono[i] = 0.5f * std::sin(2.0f * kPi * kInputHz *
                    static_cast<float>(first + i) / kRate);
            const auto frame = driver.processBlock(
                mono, blockSize, static_cast<std::uint64_t>(first),
                kRate, settings, marks, 256);
            if (frame.analysisFrames > 0)
            {
                tunex::PitchRatioTimeline::Control control;
                const std::uint64_t centre = static_cast<std::uint64_t>(first + blockSize - 1) -
                    (static_cast<std::uint64_t>(first + blockSize - 1) % 512u) - 1024u + 1023u;
                if (driver.timeline().query(centre, control))
                    std::printf("pure-tone control centre=%llu ratio=%.6f wet=%.6f marks=%d reset=%d\\n",
                        static_cast<unsigned long long>(centre), control.pitchRatio,
                        control.regionWet, frame.markCount,
                        frame.requiresRendererReset ? 1 : 0);
            }
        }
    }

    tunex::RealtimeVocalCorrectionEngine engine;    tunex::RealtimeVocalCorrectionEngine engine;
    check(engine.prepare(kRate, blockSize),
          "allocates and configures the stereo-linked real-time engine");
    check(engine.latencySamples() ==
              tunex::RealtimeVocalCorrectionEngine::LatencySamples,
          "publishes the fixed dry/wet alignment latency");

    tunex::VocalCorrectionAnalysisDriver::Settings analysis;
    analysis.minFrequencyHz = 60.0f;
    analysis.maxFrequencyHz = 1200.0f;
    analysis.pitch.keyRoot = 9; // A
    analysis.pitch.scale = tunex::ScaleType::Major;
    analysis.pitch.strengthPercent = 100.0f;
    analysis.pitch.speedPercent = 100.0f;
    analysis.pitch.humanizePercent = 0.0f;
    analysis.pitch.mode = tunex::CorrectionMode::HardTune;

    tunex::CorrectionMixStage::Settings mix;
    mix.userMix = 1.0f;
    mix.outputGain = 1.0f;
    mix.smoothingMs = 0.0f;
    mix.bypass = false;

    std::vector<float> outputLeft(totalSamples, 0.0f);
    std::vector<float> outputRight(totalSamples, 0.0f);
    float inputLeft[blockSize]{};
    float inputRight[blockSize]{};
    float blockOutLeft[blockSize]{};
    float blockOutRight[blockSize]{};
    bool processed = true;

    for (int first = 0; first < totalSamples; first += blockSize)
    {
        for (int i = 0; i < blockSize; ++i)
        {
            const float sample = 0.5f * std::sin(
                2.0f * kPi * kInputHz *
                static_cast<float>(first + i) / kRate);
            inputLeft[i] = sample;
            inputRight[i] = sample;
        }
        if (!engine.process(inputLeft, inputRight, blockSize, analysis, mix,
                            blockOutLeft, blockOutRight))
        {
            processed = false;
            break;
        }
        for (int i = 0; i < blockSize; ++i)
        {
            outputLeft[static_cast<std::size_t>(first + i)] = blockOutLeft[i];
            outputRight[static_cast<std::size_t>(first + i)] = blockOutRight[i];
        }
    }

    check(processed, "processes contiguous in-place-safe stereo blocks");
    bool finite = true;
    for (int i = 0; i < totalSamples; ++i)
        finite = finite && std::isfinite(outputLeft[static_cast<std::size_t>(i)]) &&
                 std::isfinite(outputRight[static_cast<std::size_t>(i)]);
    check(finite, "keeps both output channels finite");

    double startupEnergy = 0.0;
    for (int i = 0; i < tunex::RealtimeVocalCorrectionEngine::LatencySamples; ++i)
        startupEnergy += std::fabs(outputLeft[static_cast<std::size_t>(i)]);
    check(startupEnergy < 1.0e-5,
          "keeps dry output aligned to the declared startup latency");

    const float corrected = estimatePeak(outputLeft.data() + 8192, 4096,
                                           kRate, 195.0f, 235.0f);
    std::printf("stereo engine pitch: %.2f Hz (input %.2f Hz)\n",
                corrected, kInputHz);
    check(corrected > 216.0f && corrected < 224.0f,
          "connects live analysis and streaming PSOLA to correct 210 Hz toward A");

    bool stereoLinked = true;
    for (int i = 0; i < totalSamples; ++i)
        stereoLinked = stereoLinked &&
            std::fabs(outputLeft[static_cast<std::size_t>(i)] -
                      outputRight[static_cast<std::size_t>(i)]) < 1.0e-5f;
    check(stereoLinked, "applies one linked pitch decision consistently to L/R");

    std::printf("\n%d failure(s)\n", failures);
    return failures == 0 ? 0 : 1;
}
