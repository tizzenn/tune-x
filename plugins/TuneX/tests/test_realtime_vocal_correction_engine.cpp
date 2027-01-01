#include "../src/dsp/RealtimeVocalCorrectionEngine.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <limits>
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

float estimateAmplitude(const float* samples, int count, float sampleRate,
                        float frequency)
{
    double real = 0.0;
    double imaginary = 0.0;
    double windowSum = 0.0;
    for (int i = 0; i < count; ++i)
    {
        const double window = 0.5 - 0.5 *
            std::cos(2.0 * static_cast<double>(kPi) * i /
                     static_cast<double>(count - 1));
        const double phase = 2.0 * static_cast<double>(kPi) * frequency * i /
                             static_cast<double>(sampleRate);
        const double value = static_cast<double>(samples[i]) * window;
        real += value * std::cos(phase);
        imaginary -= value * std::sin(phase);
        windowSum += window;
    }
    return static_cast<float>(2.0 * std::hypot(real, imaginary) /
                              std::max(1.0, windowSum));
}
}

float estimateFormantPeak(const float* samples, int count, float sampleRate,
                          float fundamentalHz, float minHz, float maxHz)
{
    float amplitudes[64]{};
    int harmonics[64]{};
    int used = 0;
    const int first = std::max(1, static_cast<int>(std::ceil(minHz / fundamentalHz)));
    const int last = std::min(63, static_cast<int>(std::floor(maxHz / fundamentalHz)));
    for (int harmonic = first; harmonic <= last && used < 64; ++harmonic)
    {
        harmonics[used] = harmonic;
        amplitudes[used] = estimateAmplitude(
            samples, count, sampleRate, fundamentalHz * harmonic);
        ++used;
    }
    if (used < 3) return 0.0f;
    int peak = 0;
    for (int i = 1; i < used; ++i)
        if (amplitudes[i] > amplitudes[peak]) peak = i;
    if (peak == 0 || peak == used - 1) return fundamentalHz * harmonics[peak];
    const float left = std::log(std::max(1.0e-8f, amplitudes[peak - 1]));
    const float center = std::log(std::max(1.0e-8f, amplitudes[peak]));
    const float right = std::log(std::max(1.0e-8f, amplitudes[peak + 1]));
    const float denominator = left - 2.0f * center + right;
    float offset = std::fabs(denominator) > 1.0e-6f
        ? 0.5f * (left - right) / denominator : 0.0f;
    offset = std::max(-0.5f, std::min(0.5f, offset));
    return fundamentalHz *
        (static_cast<float>(harmonics[peak]) + offset);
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
    tunex::RealtimeVocalCorrectionEngine engine;
    check(engine.prepare(kRate, blockSize),
          "allocates and configures the stereo-linked real-time engine");
    check(engine.latencySamples() ==
              tunex::RealtimeVocalCorrectionEngine::LatencySamples,
          "publishes the fixed dry/wet alignment latency");

    tunex::VocalCorrectionAnalysisDriver::Settings analysis;
    analysis.minFrequencyHz = 60.0f;
    analysis.maxFrequencyHz = 1200.0f;
    analysis.pitch.keyRoot = 0; // C major, A is the nearest permitted note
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
            const float phase = 2.0f * kPi * kInputHz *
                static_cast<float>(first + i) / kRate;
            const float sample = 0.65f * std::sin(phase) +
                0.2f * std::sin(2.0f * phase) +
                0.1f * std::sin(3.0f * phase);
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

    // Pitch correction must retain the harmonic balance of a voiced source,
    // not merely move the fundamental to the selected note.
    const float correctedFundamental = estimateAmplitude(
        outputLeft.data() + 8192, 4096, kRate, corrected);
    const float correctedSecond = estimateAmplitude(
        outputLeft.data() + 8192, 4096, kRate, corrected * 2.0f);
    const float correctedThird = estimateAmplitude(
        outputLeft.data() + 8192, 4096, kRate, corrected * 3.0f);
    const float secondHarmonicRatio = correctedSecond /
        std::max(1.0e-6f, correctedFundamental);
    const float thirdHarmonicRatio = correctedThird /
        std::max(1.0e-6f, correctedFundamental);
    std::printf("corrected harmonic ratios: %.3f / %.3f (source %.3f / %.3f)\\n",
                secondHarmonicRatio, thirdHarmonicRatio,
                0.2f / 0.65f, 0.1f / 0.65f);
    check(secondHarmonicRatio > 0.15f && secondHarmonicRatio < 0.47f,
          "preserves the second-harmonic balance during pitch correction");
    check(thirdHarmonicRatio > 0.07f && thirdHarmonicRatio < 0.24f,
          "preserves the third-harmonic balance during pitch correction");

    bool stereoLinked = true;
    for (int i = 0; i < totalSamples; ++i)
        stereoLinked = stereoLinked &&
            std::fabs(outputLeft[static_cast<std::size_t>(i)] -
                      outputRight[static_cast<std::size_t>(i)]) < 1.0e-5f;
    check(stereoLinked, "applies one linked pitch decision consistently to L/R");

    // Downward correction must retain the same harmonic structure as upward correction.
    tunex::RealtimeVocalCorrectionEngine downwardEngine;
    const bool downwardPrepared = downwardEngine.prepare(kRate, blockSize);
    check(downwardPrepared, "prepares an engine for downward pitch correction");
    if (downwardPrepared)
    {
        std::vector<float> downwardOutput(totalSamples, 0.0f);
        bool downwardProcessed = true;
        for (int first = 0; first < totalSamples; first += blockSize)
        {
            for (int i = 0; i < blockSize; ++i)
            {
                const float phase = 2.0f * kPi * 230.0f *
                    static_cast<float>(first + i) / kRate;
                const float sample = 0.65f * std::sin(phase) +
                    0.2f * std::sin(2.0f * phase) +
                    0.1f * std::sin(3.0f * phase);
                inputLeft[i] = sample;
                inputRight[i] = sample;
            }
            if (!downwardEngine.process(inputLeft, inputRight, blockSize,
                                        analysis, mix,
                                        blockOutLeft, blockOutRight))
            {
                downwardProcessed = false;
                break;
            }
            for (int i = 0; i < blockSize; ++i)
                downwardOutput[static_cast<std::size_t>(first + i)] = blockOutLeft[i];
        }
        check(downwardProcessed, "processes a downward correction without failure");
        if (downwardProcessed)
        {
            const float downwardPitch = estimatePeak(
                downwardOutput.data() + 8192, 4096, kRate, 195.0f, 250.0f);
            const float downwardFundamental = estimateAmplitude(
                downwardOutput.data() + 8192, 4096, kRate, downwardPitch);
            const float downwardSecond = estimateAmplitude(
                downwardOutput.data() + 8192, 4096, kRate, downwardPitch * 2.0f);
            const float downwardThird = estimateAmplitude(
                downwardOutput.data() + 8192, 4096, kRate, downwardPitch * 3.0f);
            const float secondRatio = downwardSecond /
                std::max(1.0e-6f, downwardFundamental);
            const float thirdRatio = downwardThird /
                std::max(1.0e-6f, downwardFundamental);
            std::printf("downward pitch/harmonics: %.2f Hz, %.3f / %.3f\\n",
                        downwardPitch, secondRatio, thirdRatio);
            check(downwardPitch > 216.0f && downwardPitch < 224.0f,
                  "corrects 230 Hz downward to the selected A note");
            check(secondRatio > 0.15f && secondRatio < 0.47f &&
                  thirdRatio > 0.07f && thirdRatio < 0.24f,
                  "preserves second and third harmonics during downward correction");
        }
    }


    // Synthetic voiced source with three fixed spectral-envelope peaks.
    // The test estimates each peak from neighbouring harmonic amplitudes
    // before and after pitch correction; it is a regression guard, not a
    // substitute for LPC analysis or real-vocal listening.
    tunex::RealtimeVocalCorrectionEngine formantEngine;
    const bool formantPrepared = formantEngine.prepare(kRate, blockSize);
    check(formantPrepared, "prepares an engine for synthetic formant-envelope testing");
    if (formantPrepared)
    {
        constexpr float sourceFundamental = 210.0f;
        constexpr int formantSamples = 16384;
        std::vector<float> formantInput(formantSamples, 0.0f);
        std::vector<float> formantOutput(formantSamples, 0.0f);
        bool formantProcessed = true;
        for (int first = 0; first < formantSamples; first += blockSize)
        {
            for (int i = 0; i < blockSize; ++i)
            {
                const int absolute = first + i;
                const float phase = 2.0f * kPi * sourceFundamental *
                    static_cast<float>(absolute) / kRate;
                float sample = 0.0f;
                for (int harmonic = 1; harmonic <= 16; ++harmonic)
                {
                    const float frequency = sourceFundamental * harmonic;
                    const float f1 = std::exp(-0.5f *
                        std::pow((frequency - 700.0f) / 145.0f, 2.0f));
                    const float f2 = std::exp(-0.5f *
                        std::pow((frequency - 1200.0f) / 185.0f, 2.0f));
                    const float f3 = std::exp(-0.5f *
                        std::pow((frequency - 2600.0f) / 270.0f, 2.0f));
                    const float envelope = 0.025f + f1 + 0.85f * f2 + 0.65f * f3;
                    sample += envelope * std::sin(
                        static_cast<float>(harmonic) * phase +
                        0.13f * static_cast<float>(harmonic));
                }
                inputLeft[i] = sample;
                inputRight[i] = sample;
                formantInput[static_cast<std::size_t>(absolute)] = sample;
            }
            if (!formantEngine.process(inputLeft, inputRight, blockSize,
                                       analysis, mix, blockOutLeft, blockOutRight))
            {
                formantProcessed = false;
                break;
            }
            for (int i = 0; i < blockSize; ++i)
                formantOutput[static_cast<std::size_t>(first + i)] = blockOutLeft[i];
        }
        check(formantProcessed, "processes a fixed-formant synthetic voiced signal");
        if (formantProcessed)
        {
            constexpr int compareStart = 8192;
            constexpr int compareLength = 4096;
            constexpr int latency =
                tunex::RealtimeVocalCorrectionEngine::LatencySamples;
            const float sourceF1 = estimateFormantPeak(
                formantInput.data() + compareStart - latency, compareLength,
                kRate, sourceFundamental, 400.0f, 1000.0f);
            const float sourceF2 = estimateFormantPeak(
                formantInput.data() + compareStart - latency, compareLength,
                kRate, sourceFundamental, 1000.0f, 1800.0f);
            const float sourceF3 = estimateFormantPeak(
                formantInput.data() + compareStart - latency, compareLength,
                kRate, sourceFundamental, 2000.0f, 3400.0f);
            const float outputPitch = estimatePeak(
                formantOutput.data() + compareStart, compareLength,
                kRate, 195.0f, 235.0f);
            const float outputF1 = estimateFormantPeak(
                formantOutput.data() + compareStart, compareLength,
                kRate, outputPitch, 400.0f, 1000.0f);
            const float outputF2 = estimateFormantPeak(
                formantOutput.data() + compareStart, compareLength,
                kRate, outputPitch, 1000.0f, 1800.0f);
            const float outputF3 = estimateFormantPeak(
                formantOutput.data() + compareStart, compareLength,
                kRate, outputPitch, 2000.0f, 3400.0f);
            std::printf("synthetic formant peaks source/output: %.1f/%.1f, %.1f/%.1f, %.1f/%.1f Hz; F0 %.1f Hz\\n",
                        sourceF1, outputF1, sourceF2, outputF2,
                        sourceF3, outputF3, outputPitch);
            check(outputPitch > 216.0f && outputPitch < 224.0f,
                  "corrects the synthetic formant source to A");
            check(std::fabs(outputF1 - sourceF1) < 70.0f &&
                  std::fabs(outputF2 - sourceF2) < 90.0f &&
                  std::fabs(outputF3 - sourceF3) < 150.0f,
                  "keeps synthetic spectral-envelope peaks near their original frequencies");
        }
    }

    // An already-in-tune harmonic voice should not be needlessly reshaped.
    // Compare the steady-state wet render with the latency-shifted source.
    tunex::RealtimeVocalCorrectionEngine unityEngine;
    const bool unityPrepared = unityEngine.prepare(kRate, blockSize);
    check(unityPrepared, "prepares an engine for unity-pitch timbre preservation");
    if (unityPrepared)
    {
        constexpr int unitySamples = 16384;
        std::vector<float> unityInput(unitySamples, 0.0f);
        std::vector<float> unityOutput(unitySamples, 0.0f);
        bool unityProcessed = true;
        for (int first = 0; first < unitySamples; first += blockSize)
        {
            for (int i = 0; i < blockSize; ++i)
            {
                const float phase = 2.0f * kPi * 220.0f *
                    static_cast<float>(first + i) / kRate;
                const float sample = 0.65f * std::sin(phase) +
                    0.2f * std::sin(2.0f * phase) +
                    0.1f * std::sin(3.0f * phase);
                inputLeft[i] = sample;
                inputRight[i] = sample;
                unityInput[static_cast<std::size_t>(first + i)] = sample;
            }
            if (!unityEngine.process(inputLeft, inputRight, blockSize,
                                     analysis, mix,
                                     blockOutLeft, blockOutRight))
            {
                unityProcessed = false;
                break;
            }
            for (int i = 0; i < blockSize; ++i)
                unityOutput[static_cast<std::size_t>(first + i)] = blockOutLeft[i];
        }
        check(unityProcessed, "processes an already-in-tune harmonic voice");
        if (unityProcessed)
        {
            double dot = 0.0;
            double sourceEnergy = 0.0;
            double outputEnergy = 0.0;
            double errorEnergy = 0.0;
            constexpr int compareStart = 8192;
            constexpr int compareEnd = 14336;
            constexpr int latency =
                tunex::RealtimeVocalCorrectionEngine::LatencySamples;
            for (int i = compareStart; i < compareEnd; ++i)
            {
                const double source = unityInput[static_cast<std::size_t>(i - latency)];
                const double rendered = unityOutput[static_cast<std::size_t>(i)];
                dot += source * rendered;
                sourceEnergy += source * source;
                outputEnergy += rendered * rendered;
                const double error = rendered - source;
                errorEnergy += error * error;
            }
            const double correlation = dot /
                std::sqrt(std::max(1.0e-20, sourceEnergy * outputEnergy));
            const double relativeError = std::sqrt(
                errorEnergy / std::max(1.0e-20, sourceEnergy));
            std::printf("unity-pitch correlation: %.4f, relative error: %.4f\\n",
                        correlation, relativeError);
            check(correlation > 0.90,
                  "keeps an in-tune harmonic voice strongly correlated with its delayed source");
            check(relativeError < 0.45,
                  "limits waveform change when no pitch correction is required");
        }
    }

    // Some dual-mono recordings arrive polarity-inverted. Analysis must
    // fall back to the stronger channel instead of losing the centred voice.
    tunex::RealtimeVocalCorrectionEngine polarityEngine;
    const bool polarityPrepared = polarityEngine.prepare(kRate, blockSize);
    check(polarityPrepared, "prepares an engine for polarity-inverted stereo input");
    if (polarityPrepared)
    {
        constexpr int polaritySamples = 12288;
        std::vector<float> polarityLeft(polaritySamples, 0.0f);
        std::vector<float> polarityRight(polaritySamples, 0.0f);
        bool polarityProcessed = true;
        for (int first = 0; first < polaritySamples; first += blockSize)
        {
            for (int i = 0; i < blockSize; ++i)
            {
                const float phase = 2.0f * kPi * kInputHz *
                    static_cast<float>(first + i) / kRate;
                const float sample = 0.65f * std::sin(phase) +
                    0.2f * std::sin(2.0f * phase) +
                    0.1f * std::sin(3.0f * phase);
                inputLeft[i] = sample;
                inputRight[i] = -sample;
            }
            if (!polarityEngine.process(inputLeft, inputRight, blockSize,
                                        analysis, mix,
                                        blockOutLeft, blockOutRight))
            {
                polarityProcessed = false;
                break;
            }
            for (int i = 0; i < blockSize; ++i)
            {
                polarityLeft[static_cast<std::size_t>(first + i)] = blockOutLeft[i];
                polarityRight[static_cast<std::size_t>(first + i)] = blockOutRight[i];
            }
        }
        check(polarityProcessed, "processes polarity-inverted stereo without losing analysis");
        if (polarityProcessed)
        {
            const float polarityPitch = estimatePeak(
                polarityLeft.data() + 8192, 4096, kRate, 195.0f, 235.0f);
            std::printf("polarity-corrected pitch: %.2f Hz\\n", polarityPitch);
            check(polarityPitch > 216.0f && polarityPitch < 224.0f,
                  "retains pitch correction with opposite channel polarity");
            bool opposite = true;
            for (int i = 0; i < polaritySamples; ++i)
                opposite = opposite &&
                    std::fabs(polarityLeft[static_cast<std::size_t>(i)] +
                              polarityRight[static_cast<std::size_t>(i)]) < 1.0e-4f;
            check(opposite, "keeps the original L/R polarity relationship");
        }
    }

    // A voiced harmonic signal with natural vibrato should remain centred
    // on the selected scale tone instead of reproducing the input wobble.
    tunex::RealtimeVocalCorrectionEngine vibratoEngine;
    const bool vibratoPrepared = vibratoEngine.prepare(kRate, blockSize);
    check(vibratoPrepared, "prepares an engine for vibrato-stability testing");
    if (vibratoPrepared)
    {
        constexpr int vibratoSamples = 32768;
        constexpr float vibratoDepthHz = 4.0f;
        constexpr float vibratoRateHz = 5.0f;
        std::vector<float> vibratoOutput(vibratoSamples, 0.0f);
        bool vibratoProcessed = true;
        for (int first = 0; first < vibratoSamples; first += blockSize)
        {
            for (int i = 0; i < blockSize; ++i)
            {
                const float t = static_cast<float>(first + i) / kRate;
                const float phase = 2.0f * kPi *
                    (kInputHz * t + vibratoDepthHz /
                     (2.0f * kPi * vibratoRateHz) *
                     (1.0f - std::cos(2.0f * kPi * vibratoRateHz * t)));
                inputLeft[i] = 0.65f * std::sin(phase) +
                    0.2f * std::sin(2.0f * phase) +
                    0.1f * std::sin(3.0f * phase);
                inputRight[i] = inputLeft[i];
            }
            if (!vibratoEngine.process(inputLeft, inputRight, blockSize,
                                       analysis, mix,
                                       blockOutLeft, blockOutRight))
            {
                vibratoProcessed = false;
                break;
            }
            for (int i = 0; i < blockSize; ++i)
                vibratoOutput[static_cast<std::size_t>(first + i)] =
                    blockOutLeft[i];
        }
        check(vibratoProcessed, "processes a vibrato-bearing harmonic vocal signal");
        if (vibratoProcessed)
        {
            const float pitchA = estimatePeak(
                vibratoOutput.data() + 12288, 4096, kRate, 215.0f, 225.0f);
            const float pitchB = estimatePeak(
                vibratoOutput.data() + 20480, 4096, kRate, 215.0f, 225.0f);
            std::printf("vibrato-corrected pitch windows: %.2f / %.2f Hz\\n",
                        pitchA, pitchB);
            check(pitchA > 216.0f && pitchA < 224.0f &&
                  pitchB > 216.0f && pitchB < 224.0f &&
                  std::fabs(pitchA - pitchB) < 2.0f,
                  "holds a stable A target across input vibrato");
        }
    }

    // A continuous note glide crossing a scale boundary must settle on
    // the new target without losing the live stream or producing invalid audio.
    tunex::RealtimeVocalCorrectionEngine glideEngine;
    const bool glidePrepared = glideEngine.prepare(kRate, blockSize);
    check(glidePrepared, "prepares an engine for continuous note-glide testing");
    if (glidePrepared)
    {
        constexpr int glideSamples = 65536;
        constexpr float glideDuration = 0.8f;
        constexpr float glideStartHz = 205.0f;
        constexpr float glideEndHz = 245.0f;
        std::vector<float> glideOutput(glideSamples, 0.0f);
        bool glideProcessed = true;
        for (int first = 0; first < glideSamples; first += blockSize)
        {
            for (int i = 0; i < blockSize; ++i)
            {
                const float t = static_cast<float>(first + i) / kRate;
                const float slope = (glideEndHz - glideStartHz) / glideDuration;
                const float glidePhaseCycles = t <= glideDuration
                    ? glideStartHz * t + 0.5f * slope * t * t
                    : glideStartHz * glideDuration +
                      0.5f * slope * glideDuration * glideDuration +
                      glideEndHz * (t - glideDuration);
                const float phase = 2.0f * kPi * glidePhaseCycles;
                inputLeft[i] = 0.65f * std::sin(phase) +
                    0.2f * std::sin(2.0f * phase) +
                    0.1f * std::sin(3.0f * phase);
                inputRight[i] = inputLeft[i];
            }
            if (!glideEngine.process(inputLeft, inputRight, blockSize,
                                     analysis, mix,
                                     blockOutLeft, blockOutRight))
            {
                glideProcessed = false;
                break;
            }
            for (int i = 0; i < blockSize; ++i)
                glideOutput[static_cast<std::size_t>(first + i)] = blockOutLeft[i];
        }
        check(glideProcessed, "processes a continuous glide through a scale boundary");
        if (glideProcessed)
        {
            const float earlyTarget = estimatePeak(
                glideOutput.data() + 20000, 4096, kRate, 215.0f, 225.0f);
            const float lateTarget = estimatePeak(
                glideOutput.data() + 45000, 4096, kRate, 240.0f, 253.0f);
            std::printf("glide-corrected targets: %.2f / %.2f Hz\\n",
                        earlyTarget, lateTarget);
            check(earlyTarget > 216.0f && earlyTarget < 224.0f &&
                  lateTarget > 243.0f && lateTarget < 251.0f,
                  "tracks the A-to-B scale transition during a continuous glide");
            bool glideFinite = true;
            for (float sample : glideOutput)
                glideFinite = glideFinite && std::isfinite(sample);
            check(glideFinite, "keeps the complete note-glide render finite");
        }
    }

    // Verify the actual bypass impulse delay, not only the metadata value.
    tunex::RealtimeVocalCorrectionEngine latencyEngine;
    const bool latencyPrepared = latencyEngine.prepare(kRate, blockSize);
    check(latencyPrepared, "prepares a fresh engine for the latency impulse test");
    if (latencyPrepared)
    {
        tunex::CorrectionMixStage::Settings bypassMix = mix;
        bypassMix.bypass = true;
        constexpr int impulseAt = 64;
        constexpr int latencyTestSamples = 4096;
        std::vector<float> latencyOutput(
            static_cast<std::size_t>(latencyTestSamples), 0.0f);
        bool latencyProcessed = true;
        for (int first = 0; first < latencyTestSamples; first += blockSize)
        {
            for (int i = 0; i < blockSize; ++i)
            {
                const int absolute = first + i;
                inputLeft[i] = absolute == impulseAt ? 0.75f : 0.0f;
                inputRight[i] = inputLeft[i];
            }
            if (!latencyEngine.process(inputLeft, inputRight, blockSize,
                                       analysis, bypassMix,
                                       blockOutLeft, blockOutRight))
            {
                latencyProcessed = false;
                break;
            }
            for (int i = 0; i < blockSize; ++i)
                latencyOutput[static_cast<std::size_t>(first + i)] =
                    blockOutLeft[i];
        }
        check(latencyProcessed, "processes the bypass impulse stream");
        int peakIndex = -1;
        float peakMagnitude = 0.0f;
        for (int i = 0; i < latencyTestSamples; ++i)
        {
            const float magnitude = std::fabs(
                latencyOutput[static_cast<std::size_t>(i)]);
            if (magnitude > peakMagnitude)
            {
                peakMagnitude = magnitude;
                peakIndex = i;
            }
        }
        check(peakIndex == impulseAt +
                  tunex::RealtimeVocalCorrectionEngine::LatencySamples &&
              std::fabs(peakMagnitude - 0.75f) < 1.0e-5f,
              "aligns the actual bypass impulse to exactly 2048 samples");
    }



    // Exercise additional supported host rates and callback block sizes.
    const auto testLatencyConfiguration = [&check, &analysis, &mix](
        float rate, int block)
    {
        tunex::CorrectionMixStage::Settings latencyBypass = mix;
        latencyBypass.bypass = true;
        tunex::RealtimeVocalCorrectionEngine candidate;
        const bool prepared = candidate.prepare(rate, block);
        check(prepared, "prepares an additional sample-rate/block-size configuration");
        if (!prepared) return;

        constexpr int impulseSample = 17;
        const int total = tunex::RealtimeVocalCorrectionEngine::LatencySamples +
                          block * 3;
        std::vector<float> left(static_cast<std::size_t>(total), 0.0f);
        std::vector<float> right(static_cast<std::size_t>(total), 0.0f);
        left[impulseSample] = 0.5f;
        right[impulseSample] = 0.5f;

        bool ok = true;
        for (int first = 0; first < total; first += block)
        {
            // Deliberately alias each input with its output, as in MPC.
            float* channelL = left.data() + first;
            float* channelR = right.data() + first;
            if (!candidate.process(channelL, channelR, block, analysis,
                                   latencyBypass, channelL, channelR))
            {
                ok = false;
                break;
            }
        }
        check(ok, "processes in-place audio without callback failure");
        if (!ok) return;

        const auto peak = std::max_element(
            left.begin(), left.end(),
            [](float a, float b) { return std::fabs(a) < std::fabs(b); });
        const int peakIndex = static_cast<int>(peak - left.begin());
        check(peakIndex == impulseSample +
                  tunex::RealtimeVocalCorrectionEngine::LatencySamples &&
              std::fabs(*peak - 0.5f) < 1.0e-5f,
              "preserves exact 2048-sample latency at another callback configuration");
    };

    testLatencyConfiguration(48000.0f, 64);
    testLatencyConfiguration(48000.0f, 512);
    testLatencyConfiguration(44100.0f, 128);


    // MPC can expose a mono track with one buffer reused for both channels.
    tunex::RealtimeVocalCorrectionEngine monoEngine;
    const bool monoPrepared = monoEngine.prepare(kRate, blockSize);
    check(monoPrepared, "prepares the engine for mono host routing");
    if (monoPrepared)
    {
        tunex::CorrectionMixStage::Settings monoBypass = mix;
        monoBypass.bypass = true;
        constexpr int monoImpulseAt = 31;
        std::vector<float> mono(
            static_cast<std::size_t>(tunex::RealtimeVocalCorrectionEngine::LatencySamples +
                                     blockSize * 2), 0.0f);
        mono[monoImpulseAt] = 0.375f;
        bool monoProcessed = true;
        for (int first = 0; first < static_cast<int>(mono.size()); first += blockSize)
        {
            float* channel = mono.data() + first;
            if (!monoEngine.process(channel, channel, blockSize, analysis,
                                    monoBypass, channel, channel))
            {
                monoProcessed = false;
                break;
            }
        }
        check(monoProcessed, "processes a mono buffer aliased as L/R input and output");
        const auto peak = std::max_element(
            mono.begin(), mono.end(),
            [](float a, float b) { return std::fabs(a) < std::fabs(b); });
        check(static_cast<int>(peak - mono.begin()) ==
                  monoImpulseAt + tunex::RealtimeVocalCorrectionEngine::LatencySamples &&
              std::fabs(*peak - 0.375f) < 1.0e-5f,
              "preserves mono audio and exact latency under full buffer aliasing");
    }

    // Invalid detector settings must not make the host-level plugin fall
    // back to undelayed input. The engine should keep its fixed-latency dry
    // path alive while analysis is unavailable.
    tunex::RealtimeVocalCorrectionEngine recoveryEngine;
    const bool recoveryPrepared = recoveryEngine.prepare(kRate, blockSize);
    check(recoveryPrepared, "prepares an engine for analysis-failure recovery");
    if (recoveryPrepared)
    {
        auto invalidAnalysis = analysis;
        invalidAnalysis.maxFrequencyHz = 30.0f; // deliberately below minFrequencyHz
        auto recoveryMix = mix;
        recoveryMix.bypass = true;
        constexpr int recoveryImpulseAt = 13;
        constexpr int recoverySamples =
            tunex::RealtimeVocalCorrectionEngine::LatencySamples + blockSize * 2;
        std::vector<float> recoveryLeft(recoverySamples, 0.0f);
        std::vector<float> recoveryRight(recoverySamples, 0.0f);
        recoveryLeft[recoveryImpulseAt] = 0.625f;
        recoveryRight[recoveryImpulseAt] = 0.625f;
        bool recoveryProcessed = true;
        for (int first = 0; first < recoverySamples; first += blockSize)
        {
            float inL[blockSize]{};
            float inR[blockSize]{};
            float outL[blockSize]{};
            float outR[blockSize]{};
            for (int i = 0; i < blockSize; ++i)
            {
                inL[i] = recoveryLeft[static_cast<std::size_t>(first + i)];
                inR[i] = recoveryRight[static_cast<std::size_t>(first + i)];
            }
            if (!recoveryEngine.process(inL, inR, blockSize, invalidAnalysis,
                                        recoveryMix, outL, outR))
            {
                recoveryProcessed = false;
                break;
            }
            for (int i = 0; i < blockSize; ++i)
            {
                recoveryLeft[static_cast<std::size_t>(first + i)] = outL[i];
                recoveryRight[static_cast<std::size_t>(first + i)] = outR[i];
            }
        }
        check(recoveryProcessed,
              "keeps processing when pitch analysis settings are invalid");
        const auto recoveryPeak = std::max_element(
            recoveryLeft.begin(), recoveryLeft.end(),
            [](float a, float b) { return std::fabs(a) < std::fabs(b); });
        check(static_cast<int>(recoveryPeak - recoveryLeft.begin()) ==
                  recoveryImpulseAt +
                      tunex::RealtimeVocalCorrectionEngine::LatencySamples &&
              std::fabs(*recoveryPeak - 0.625f) < 1.0e-5f,
              "preserves the exact delayed-dry impulse during analysis failure");
    }


    // Recover from repeated invalid analysis blocks without restarting the
    // delayed dry path or shifting the host timeline.
    tunex::RealtimeVocalCorrectionEngine switchEngine;
    const bool switchPrepared = switchEngine.prepare(kRate, blockSize);
    check(switchPrepared, "prepares an engine for invalid-to-valid analysis recovery");
    if (switchPrepared)
    {
        auto switchInvalid = analysis;
        switchInvalid.maxFrequencyHz = 30.0f;
        auto switchMix = mix;
        switchMix.bypass = true;
        constexpr int switchImpulseAt = 19;
        constexpr int switchSamples =
            tunex::RealtimeVocalCorrectionEngine::LatencySamples + 4096;
        std::vector<float> switchLeft(switchSamples, 0.0f);
        std::vector<float> switchRight(switchSamples, 0.0f);
        switchLeft[switchImpulseAt] = 0.4375f;
        switchRight[switchImpulseAt] = 0.4375f;
        bool switchProcessed = true;
        for (int first = 0; first < switchSamples; first += blockSize)
        {
            float inL[blockSize]{};
            float inR[blockSize]{};
            float outL[blockSize]{};
            float outR[blockSize]{};
            for (int i = 0; i < blockSize; ++i)
            {
                inL[i] = switchLeft[static_cast<std::size_t>(first + i)];
                inR[i] = switchRight[static_cast<std::size_t>(first + i)];
            }
            const auto& activeAnalysis = first < 1024 ? switchInvalid : analysis;
            if (!switchEngine.process(inL, inR, blockSize, activeAnalysis,
                                      switchMix, outL, outR))
            {
                switchProcessed = false;
                break;
            }
            for (int i = 0; i < blockSize; ++i)
            {
                switchLeft[static_cast<std::size_t>(first + i)] = outL[i];
                switchRight[static_cast<std::size_t>(first + i)] = outR[i];
            }
        }
        check(switchProcessed,
              "continues processing while analysis recovers from invalid to valid settings");
        const auto switchPeak = std::max_element(
            switchLeft.begin(), switchLeft.end(),
            [](float a, float b) { return std::fabs(a) < std::fabs(b); });
        check(static_cast<int>(switchPeak - switchLeft.begin()) ==
                  switchImpulseAt +
                      tunex::RealtimeVocalCorrectionEngine::LatencySamples &&
              std::fabs(*switchPeak - 0.4375f) < 1.0e-5f,
              "keeps dry latency and impulse amplitude continuous across analysis recovery");
    }

    // Non-finite host samples are sanitized before either the analysis or
    // the independent emergency dry path sees them. The delayed impulse must
    // retain its exact sample position and amplitude after those bad samples.
    tunex::RealtimeVocalCorrectionEngine nonFiniteEngine;
    const bool nonFinitePrepared = nonFiniteEngine.prepare(kRate, blockSize);
    check(nonFinitePrepared, "prepares an engine for non-finite input recovery");
    if (nonFinitePrepared)
    {
        auto nonFiniteMix = mix;
        nonFiniteMix.bypass = true;
        constexpr int nonFiniteImpulseAt = 47;
        constexpr int nonFiniteSamples =
            tunex::RealtimeVocalCorrectionEngine::LatencySamples + blockSize * 2;
        std::vector<float> nonFiniteOutput(
            static_cast<std::size_t>(nonFiniteSamples), 0.0f);
        bool nonFiniteProcessed = true;
        for (int first = 0; first < nonFiniteSamples; first += blockSize)
        {
            float inL[blockSize]{};
            float inR[blockSize]{};
            float outL[blockSize]{};
            float outR[blockSize]{};
            for (int i = 0; i < blockSize; ++i)
            {
                const int absolute = first + i;
                inL[i] = absolute == 5
                    ? std::numeric_limits<float>::quiet_NaN()
                    : absolute == 11
                        ? std::numeric_limits<float>::infinity()
                        : absolute == nonFiniteImpulseAt ? 0.3125f : 0.0f;
                inR[i] = inL[i];
            }
            if (!nonFiniteEngine.process(inL, inR, blockSize, analysis,
                                         nonFiniteMix, outL, outR))
            {
                nonFiniteProcessed = false;
                break;
            }
            for (int i = 0; i < blockSize; ++i)
                nonFiniteOutput[static_cast<std::size_t>(first + i)] = outL[i];
        }
        check(nonFiniteProcessed,
              "continues processing after NaN and infinity input samples");
        bool nonFiniteOutputClean = true;
        for (float sample : nonFiniteOutput)
            nonFiniteOutputClean = nonFiniteOutputClean && std::isfinite(sample);
        check(nonFiniteOutputClean,
              "keeps the delayed output finite after non-finite input samples");
        const auto nonFinitePeak = std::max_element(
            nonFiniteOutput.begin(), nonFiniteOutput.end(),
            [](float a, float b) { return std::fabs(a) < std::fabs(b); });
        check(static_cast<int>(nonFinitePeak - nonFiniteOutput.begin()) ==
                  nonFiniteImpulseAt +
                      tunex::RealtimeVocalCorrectionEngine::LatencySamples &&
              std::fabs(*nonFinitePeak - 0.3125f) < 1.0e-5f,
              "preserves exact delayed-dry timing and amplitude after input sanitization");
    }


    // Two large but finite stereo channels must not overflow merely
    // while the linked mono analysis signal is formed. The delayed dry
    // fallback must remain finite and retain its exact sample alignment.
    tunex::RealtimeVocalCorrectionEngine largeFiniteEngine;
    const bool largeFinitePrepared = largeFiniteEngine.prepare(kRate, blockSize);
    check(largeFinitePrepared, "prepares an engine for large finite stereo input");
    if (largeFinitePrepared)
    {
        auto largeFiniteMix = mix;
        largeFiniteMix.bypass = true;
        constexpr int largeFiniteImpulseAt = 23;
        constexpr int largeFiniteSamples =
            tunex::RealtimeVocalCorrectionEngine::LatencySamples + blockSize * 2;
        const float largeValue = 0.75f * std::numeric_limits<float>::max();
        std::vector<float> largeFiniteOutput(
            static_cast<std::size_t>(largeFiniteSamples), 0.0f);
        bool largeFiniteProcessed = true;
        for (int first = 0; first < largeFiniteSamples; first += blockSize)
        {
            float inL[blockSize]{};
            float inR[blockSize]{};
            float outL[blockSize]{};
            float outR[blockSize]{};
            for (int i = 0; i < blockSize; ++i)
            {
                const int absolute = first + i;
                inL[i] = absolute == largeFiniteImpulseAt ? largeValue : 0.0f;
                inR[i] = inL[i];
            }
            if (!largeFiniteEngine.process(inL, inR, blockSize, analysis,
                                           largeFiniteMix, outL, outR))
            {
                largeFiniteProcessed = false;
                break;
            }
            for (int i = 0; i < blockSize; ++i)
                largeFiniteOutput[static_cast<std::size_t>(first + i)] = outL[i];
        }
        check(largeFiniteProcessed,
              "continues processing after very large finite stereo samples");
        bool largeFiniteClean = true;
        for (float sample : largeFiniteOutput)
            largeFiniteClean = largeFiniteClean && std::isfinite(sample);
        check(largeFiniteClean,
              "keeps delayed output finite after large finite stereo samples");
        const auto largeFinitePeak = std::max_element(
            largeFiniteOutput.begin(), largeFiniteOutput.end(),
            [](float a, float b) { return std::fabs(a) < std::fabs(b); });
        check(static_cast<int>(largeFinitePeak - largeFiniteOutput.begin()) ==
                  largeFiniteImpulseAt +
                      tunex::RealtimeVocalCorrectionEngine::LatencySamples &&
              *largeFinitePeak == largeValue,
              "preserves large finite impulse amplitude and exact dry latency");
    }


    // Extreme but finite input combined with the maximum supported
    // output gain can overflow the wet mix stage. The engine must contain
    // that failure and return the independently delayed, unscaled dry signal.
    tunex::RealtimeVocalCorrectionEngine gainGuardEngine;
    const bool gainGuardPrepared = gainGuardEngine.prepare(kRate, blockSize);
    check(gainGuardPrepared, "prepares an engine for non-finite render containment");
    if (gainGuardPrepared)
    {
        auto gainGuardMix = mix;
        gainGuardMix.bypass = true;
        gainGuardMix.outputGain = 4.0f;
        constexpr int gainGuardImpulseAt = 29;
        constexpr int gainGuardSamples =
            tunex::RealtimeVocalCorrectionEngine::LatencySamples + blockSize * 2;
        const float gainGuardValue =
            0.75f * std::numeric_limits<float>::max();
        std::vector<float> gainGuardOutput(
            static_cast<std::size_t>(gainGuardSamples), 0.0f);
        std::vector<float> gainGuardOutputRight(
            static_cast<std::size_t>(gainGuardSamples), 0.0f);
        bool gainGuardProcessed = true;
        for (int first = 0; first < gainGuardSamples; first += blockSize)
        {
            float inL[blockSize]{};
            float inR[blockSize]{};
            float outL[blockSize]{};
            float outR[blockSize]{};
            for (int i = 0; i < blockSize; ++i)
            {
                const int absolute = first + i;
                inL[i] = absolute == gainGuardImpulseAt ? gainGuardValue : 0.0f;
                inR[i] = inL[i];
            }
            if (!gainGuardEngine.process(inL, inR, blockSize, analysis,
                                         gainGuardMix, outL, outR))
            {
                gainGuardProcessed = false;
                break;
            }
            for (int i = 0; i < blockSize; ++i)
            {
                gainGuardOutput[static_cast<std::size_t>(first + i)] = outL[i];
                gainGuardOutputRight[static_cast<std::size_t>(first + i)] = outR[i];
            }
        }
        check(gainGuardProcessed,
              "contains extreme finite-output overflow without stopping the stream");
        bool gainGuardFinite = true;
        for (std::size_t i = 0; i < gainGuardOutput.size(); ++i)
            gainGuardFinite = gainGuardFinite &&
                std::isfinite(gainGuardOutput[i]) &&
                std::isfinite(gainGuardOutputRight[i]);
        check(gainGuardFinite,
              "never emits NaN or infinity after an extreme gain-stage overflow");
        const auto gainGuardPeak = std::max_element(
            gainGuardOutput.begin(), gainGuardOutput.end(),
            [](float a, float b) { return std::fabs(a) < std::fabs(b); });
        const auto gainGuardPeakRight = std::max_element(
            gainGuardOutputRight.begin(), gainGuardOutputRight.end(),
            [](float a, float b) { return std::fabs(a) < std::fabs(b); });
        const auto expectedGainGuardPeak =
            gainGuardImpulseAt +
            tunex::RealtimeVocalCorrectionEngine::LatencySamples;
        check(static_cast<int>(gainGuardPeak - gainGuardOutput.begin()) ==
                  expectedGainGuardPeak &&
              static_cast<int>(gainGuardPeakRight - gainGuardOutputRight.begin()) ==
                  expectedGainGuardPeak &&
              *gainGuardPeak == gainGuardValue &&
              *gainGuardPeakRight == gainGuardValue,
              "both channels fall back to the exact latency-aligned dry impulse");
    }


    // Force the analysis-recovery dry retry with invalid detection
    // settings, while extreme output gain makes its normal mix stage overflow.
    // The emergency dry safety line must cover this alternate branch too.
    tunex::RealtimeVocalCorrectionEngine recoveryGuardEngine;
    const bool recoveryGuardPrepared = recoveryGuardEngine.prepare(kRate, blockSize);
    check(recoveryGuardPrepared,
          "prepares an engine for analysis-recovery output containment");
    if (recoveryGuardPrepared)
    {
        auto invalidAnalysis = analysis;
        invalidAnalysis.detectionPercent = 101.0f;
        auto recoveryMix = mix;
        recoveryMix.outputGain = 4.0f;
        constexpr int recoveryImpulseAt = 13;
        constexpr int recoverySamples =
            tunex::RealtimeVocalCorrectionEngine::LatencySamples + blockSize * 2;
        const float recoveryValue = 0.75f * std::numeric_limits<float>::max();
        std::vector<float> recoveryLeft(static_cast<std::size_t>(recoverySamples), 0.0f);
        std::vector<float> recoveryRight(static_cast<std::size_t>(recoverySamples), 0.0f);
        bool recoveryProcessed = true;
        for (int first = 0; first < recoverySamples; first += blockSize)
        {
            float inL[blockSize]{};
            float inR[blockSize]{};
            float outL[blockSize]{};
            float outR[blockSize]{};
            for (int i = 0; i < blockSize; ++i)
            {
                const int absolute = first + i;
                inL[i] = absolute == recoveryImpulseAt ? recoveryValue : 0.0f;
                inR[i] = inL[i];
            }
            if (!recoveryGuardEngine.process(inL, inR, blockSize,
                                             invalidAnalysis, recoveryMix,
                                             outL, outR))
            {
                recoveryProcessed = false;
                break;
            }
            for (int i = 0; i < blockSize; ++i)
            {
                recoveryLeft[static_cast<std::size_t>(first + i)] = outL[i];
                recoveryRight[static_cast<std::size_t>(first + i)] = outR[i];
            }
        }
        check(recoveryProcessed,
              "analysis-recovery path keeps processing after invalid analysis settings");
        bool recoveryFinite = true;
        for (std::size_t i = 0; i < recoveryLeft.size(); ++i)
            recoveryFinite = recoveryFinite &&
                std::isfinite(recoveryLeft[i]) && std::isfinite(recoveryRight[i]);
        check(recoveryFinite,
              "analysis-recovery path never emits non-finite stereo samples");
        const int expectedRecoveryPeak =
            recoveryImpulseAt + tunex::RealtimeVocalCorrectionEngine::LatencySamples;
        check(recoveryLeft[static_cast<std::size_t>(expectedRecoveryPeak)] ==
                  recoveryValue &&
              recoveryRight[static_cast<std::size_t>(expectedRecoveryPeak)] ==
                  recoveryValue,
              "analysis-recovery overflow falls back to exact delayed dry audio");
    }


    // Long-running stream stress: vary legal host callback sizes while the
    // voice moves through several notes and brief unvoiced gaps. This guards
    // absolute sample accounting, fixed-buffer bounds and finite output over
    // many consecutive real-time callbacks.
    tunex::RealtimeVocalCorrectionEngine streamEngine;
    constexpr int streamMaxBlock = 512;
    const bool streamPrepared = streamEngine.prepare(48000.0f, streamMaxBlock);
    check(streamPrepared, "prepares a long-stream engine at 48 kHz");
    if (streamPrepared)
    {
        constexpr int streamBlocks = 1024;
        const int blockSizes[] = {64, 128, 256, 512};
        float streamInLeft[streamMaxBlock]{};
        float streamInRight[streamMaxBlock]{};
        float streamOutLeft[streamMaxBlock]{};
        float streamOutRight[streamMaxBlock]{};
        std::uint64_t expectedSample = 0;
        bool streamProcessed = true;
        bool streamFinite = true;
        float streamPeak = 0.0f;
        auto streamAnalysis = analysis;
        streamAnalysis.maxFrequencyHz = 1200.0f;

        for (int block = 0; block < streamBlocks; ++block)
        {
            const int count = blockSizes[block % 4];
            const float frequency = block < 256 ? 185.0f
                : block < 512 ? 210.0f
                : block < 768 ? 230.0f : 245.0f;
            for (int i = 0; i < count; ++i)
            {
                const std::uint64_t absolute = expectedSample +
                    static_cast<std::uint64_t>(i);
                const float phase = 2.0f * kPi * frequency *
                    static_cast<float>(absolute) / 48000.0f;
                const bool unvoicedGap = (block % 193) == 192;
                const float sample = unvoicedGap ? 0.0f
                    : 0.55f * std::sin(phase) +
                      0.18f * std::sin(2.0f * phase) +
                      0.08f * std::sin(3.0f * phase);
                streamInLeft[i] = sample;
                streamInRight[i] = sample;
            }

            if (!streamEngine.process(
                    streamInLeft, streamInRight, count, streamAnalysis,
                    mix, streamOutLeft, streamOutRight))
            {
                streamProcessed = false;
                break;
            }

            for (int i = 0; i < count; ++i)
            {
                const float left = streamOutLeft[i];
                const float right = streamOutRight[i];
                streamFinite = streamFinite &&
                    std::isfinite(left) && std::isfinite(right);
                streamPeak = std::max(streamPeak,
                    std::max(std::fabs(left), std::fabs(right)));
            }
            expectedSample += static_cast<std::uint64_t>(count);
            if (streamEngine.nextInputSample() != expectedSample)
            {
                streamProcessed = false;
                break;
            }
        }

        check(streamProcessed,
              "processes 1024 consecutive callbacks with changing block sizes and pitch");
        check(streamFinite,
              "keeps both channels finite throughout the long stream");
        check(streamPeak < 8.0f,
              "keeps long-stream output within a bounded peak level");
        check(streamEngine.nextInputSample() == expectedSample,
              "keeps absolute sample accounting exact across variable callback sizes");
    }


    // A transport reset must flush delayed dry audio and restart the absolute
    // sample clock. An impulse queued before reset must never leak into the
    // new transport, while a post-reset impulse must retain exact latency.
    tunex::RealtimeVocalCorrectionEngine resetEngine;
    const bool resetPrepared = resetEngine.prepare(kRate, blockSize);
    check(resetPrepared, "prepares an engine for transport-reset isolation");
    if (resetPrepared)
    {
        auto resetMix = mix;
        resetMix.bypass = true;
        float inL[blockSize]{};
        float inR[blockSize]{};
        float outL[blockSize]{};
        float outR[blockSize]{};

        inL[17] = 0.6875f;
        inR[17] = 0.6875f;
        bool preResetProcessed = resetEngine.process(
            inL, inR, blockSize, analysis, resetMix, outL, outR);
        for (int i = 0; i < blockSize; ++i)
            inL[i] = inR[i] = 0.0f;
        for (int block = 1; block < 4 && preResetProcessed; ++block)
            preResetProcessed = resetEngine.process(
                inL, inR, blockSize, analysis, resetMix, outL, outR);
        check(preResetProcessed && resetEngine.nextInputSample() ==
                  static_cast<std::uint64_t>(blockSize * 4),
              "queues pre-reset audio on the old transport timeline");

        const bool resetOk = resetEngine.reset();
        check(resetOk && resetEngine.nextInputSample() == 0,
              "resets the engine sample clock and all delayed paths");

        bool staleAudioAbsent = resetOk;
        for (int block = 0; block < 10 && staleAudioAbsent; ++block)
        {
            if (!resetEngine.process(inL, inR, blockSize, analysis,
                                     resetMix, outL, outR))
            {
                staleAudioAbsent = false;
                break;
            }
            for (int i = 0; i < blockSize; ++i)
                staleAudioAbsent = staleAudioAbsent &&
                    std::fabs(outL[i]) < 1.0e-7f &&
                    std::fabs(outR[i]) < 1.0e-7f;
        }
        check(staleAudioAbsent,
              "pre-reset delayed audio never leaks into the restarted transport");

        constexpr int postResetImpulseAt = 31;
        constexpr int postResetBlocks = 9;
        std::vector<float> postResetOutput(
            static_cast<std::size_t>(postResetBlocks * blockSize), 0.0f);
        bool postResetProcessed = true;
        for (int block = 0; block < postResetBlocks; ++block)
        {
            for (int i = 0; i < blockSize; ++i)
            {
                const int absolute = block * blockSize + i;
                inL[i] = absolute == postResetImpulseAt ? 0.3125f : 0.0f;
                inR[i] = inL[i];
            }
            if (!resetEngine.process(inL, inR, blockSize, analysis,
                                     resetMix, outL, outR))
            {
                postResetProcessed = false;
                break;
            }
            for (int i = 0; i < blockSize; ++i)
                postResetOutput[static_cast<std::size_t>(
                    block * blockSize + i)] = outL[i];
        }
        check(postResetProcessed,
              "continues processing normally after transport reset");
        const auto postResetPeak = std::max_element(
            postResetOutput.begin(), postResetOutput.end(),
            [](float a, float b) { return std::fabs(a) < std::fabs(b); });
        check(postResetProcessed &&
                  static_cast<int>(postResetPeak - postResetOutput.begin()) ==
                      postResetImpulseAt +
                          tunex::RealtimeVocalCorrectionEngine::LatencySamples &&
                  std::fabs(*postResetPeak - 0.3125f) < 1.0e-5f,
              "post-reset audio retains exact 2048-sample latency and amplitude");
    }


    // Exercise the documented maximum callback size. This catches accidental
    // dependence on the smaller block sizes used by the long-stream test.
    tunex::RealtimeVocalCorrectionEngine maximumBlockEngine;
    constexpr int maximumBlockSize = 8192;
    const bool maximumBlockPrepared =
        maximumBlockEngine.prepare(48000.0f, maximumBlockSize);
    check(maximumBlockPrepared,
          "prepares the engine at its maximum supported callback size");
    if (maximumBlockPrepared)
    {
        auto maximumBlockMix = mix;
        maximumBlockMix.bypass = true;
        std::vector<float> maximumInputLeft(maximumBlockSize, 0.0f);
        std::vector<float> maximumInputRight(maximumBlockSize, 0.0f);
        std::vector<float> maximumOutputLeft(maximumBlockSize, 0.0f);
        std::vector<float> maximumOutputRight(maximumBlockSize, 0.0f);
        constexpr int maximumImpulseAt = 123;
        maximumInputLeft[maximumImpulseAt] = 0.375f;
        maximumInputRight[maximumImpulseAt] = -0.25f;
        const bool maximumProcessed = maximumBlockEngine.process(
            maximumInputLeft.data(), maximumInputRight.data(),
            maximumBlockSize, analysis, maximumBlockMix,
            maximumOutputLeft.data(), maximumOutputRight.data());
        check(maximumProcessed,
              "processes one full 8192-sample callback without buffer overflow");
        bool maximumFinite = true;
        for (int i = 0; i < maximumBlockSize; ++i)
            maximumFinite = maximumFinite &&
                std::isfinite(maximumOutputLeft[static_cast<std::size_t>(i)]) &&
                std::isfinite(maximumOutputRight[static_cast<std::size_t>(i)]);
        check(maximumFinite,
              "keeps both channels finite at the maximum callback size");
        const int maximumExpectedAt = maximumImpulseAt +
            tunex::RealtimeVocalCorrectionEngine::LatencySamples;
        check(maximumOutputLeft[static_cast<std::size_t>(maximumExpectedAt)] ==
                  0.375f &&
              maximumOutputRight[static_cast<std::size_t>(maximumExpectedAt)] ==
                  -0.25f,
              "preserves exact stereo impulse amplitude and 2048-sample latency at maximum block size");
    }

    tunex::RealtimeVocalCorrectionEngine oversizedBlockEngine;
    check(!oversizedBlockEngine.prepare(48000.0f, maximumBlockSize + 1),
          "rejects callback sizes above the documented 8192-sample maximum");

    std::printf("\n%d failure(s)\n", failures);
    return failures == 0 ? 0 : 1;
}
