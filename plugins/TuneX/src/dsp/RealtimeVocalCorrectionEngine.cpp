#include "RealtimeVocalCorrectionEngine.h"

#include "PitchMarkGenerator.h"

#include <algorithm>
#include <cmath>
#include <new>

namespace tunex
{
namespace
{
constexpr int kControlCapacity = 256;
constexpr int kEventCapacity = 1024;
constexpr int kHistoryMinimum = 16384;
constexpr int kDryDelayCapacity = RealtimeVocalCorrectionEngine::LatencySamples + 1;
}

bool RealtimeVocalCorrectionEngine::Channel::configure(
    int maxBlockSize, int grainCapacity, int overlapCapacity,
    int historyCapacity)
{
    try
    {
        history.assign(static_cast<std::size_t>(historyCapacity), 0.0f);
        overlapSamples.assign(static_cast<std::size_t>(overlapCapacity), 0.0f);
        overlapWeights.assign(static_cast<std::size_t>(overlapCapacity), 0.0f);
        overlapTags.assign(static_cast<std::size_t>(overlapCapacity), 0);
        eventQueue.assign(kEventCapacity, {});
        eventScratch.assign(kEventCapacity, {});
        synthesisMarks.assign(kEventCapacity, 0);
        sourceCenters.assign(kEventCapacity, 0);
        sourcePeriods.assign(kEventCapacity, 0.0f);
        eventRatios.assign(kEventCapacity, 1.0f);
        grainSamples.assign(static_cast<std::size_t>(grainCapacity), 0.0f);
        grainWeights.assign(static_cast<std::size_t>(grainCapacity), 0.0f);
        controlScratch.assign(kEventCapacity, {});
        ratioScratch.assign(kEventCapacity, 1.0f);
        markWetScratch.assign(kEventCapacity, 0.0f);
        dryDelay.assign(kDryDelayCapacity, 0.0f);
        dryScratch.assign(static_cast<std::size_t>(maxBlockSize), 0.0f);
        correctedScratch.assign(static_cast<std::size_t>(maxBlockSize), 0.0f);
        wetEnvelopeScratch.assign(static_cast<std::size_t>(maxBlockSize), 0.0f);
        output.assign(static_cast<std::size_t>(maxBlockSize), 0.0f);
    }
    catch (const std::bad_alloc&)
    {
        return false;
    }

    return pipeline.configure(
        history.data(), static_cast<int>(history.size()),
        overlapSamples.data(), overlapWeights.data(), overlapTags.data(),
        static_cast<int>(overlapSamples.size()),
        eventQueue.data(), static_cast<int>(eventQueue.size()),
        eventScratch.data(), synthesisMarks.data(), sourceCenters.data(),
        sourcePeriods.data(), eventRatios.data(),
        static_cast<int>(eventScratch.size()),
        grainSamples.data(), grainWeights.data(),
        static_cast<int>(grainSamples.size()),
        controlScratch.data(), ratioScratch.data(), markWetScratch.data(),
        static_cast<int>(controlScratch.size()),
        dryDelay.data(), static_cast<int>(dryDelay.size()),
        LatencySamples, dryScratch.data(), correctedScratch.data(),
        wetEnvelopeScratch.data(), maxBlockSize);
}

bool RealtimeVocalCorrectionEngine::prepare(float sampleRate,
                                             int maxBlockSize)
{
    ready_ = false;
    if (!std::isfinite(sampleRate) || sampleRate < 8000.0f ||
        sampleRate > MaximumSupportedSampleRate ||
        maxBlockSize < 1 || maxBlockSize > 8192)
        return false;

    const int grainCapacity = 2 * static_cast<int>(std::ceil(
        sampleRate / MinimumVoiceHz / 0.25f)) + 1;
    const int overlapCapacity = std::max(32768, grainCapacity * 2);
    const int historyCapacity = std::max(
        kHistoryMinimum,
        4 * static_cast<int>(std::ceil(sampleRate / MinimumVoiceHz)));

    try
    {
        controlSamples_.assign(kControlCapacity, 0);
        controlRatios_.assign(kControlCapacity, 1.0f);
        controlWet_.assign(kControlCapacity, 0.0f);
        marks_.assign(PitchMarkGenerator::MaxMarks, 0);
        monoScratch_.assign(static_cast<std::size_t>(maxBlockSize), 0.0f);
        inputLeftScratch_.assign(static_cast<std::size_t>(maxBlockSize), 0.0f);
        inputRightScratch_.assign(static_cast<std::size_t>(maxBlockSize), 0.0f);
        emergencyDryLeftStorage_.assign(LatencySamples, 0.0f);
        emergencyDryRightStorage_.assign(LatencySamples, 0.0f);
        emergencyDryLeftScratch_.assign(static_cast<std::size_t>(maxBlockSize), 0.0f);
        emergencyDryRightScratch_.assign(static_cast<std::size_t>(maxBlockSize), 0.0f);
    }
    catch (const std::bad_alloc&)
    {
        return false;
    }

    VocalCorrectionAnalysisDriver::Settings analysisSettings;
    if (!analysis_.configure(controlSamples_.data(), controlRatios_.data(),
                             controlWet_.data(),
                             static_cast<int>(controlSamples_.size()),
                             analysisSettings) ||
        !left_.configure(maxBlockSize, grainCapacity, overlapCapacity,
                         historyCapacity) ||
        !right_.configure(maxBlockSize, grainCapacity, overlapCapacity,
                          historyCapacity))
        return false;

    if (!emergencyDryLeftDelay_.configure(
            emergencyDryLeftStorage_.data(),
            static_cast<int>(emergencyDryLeftStorage_.size()),
            LatencySamples) ||
        !emergencyDryRightDelay_.configure(
            emergencyDryRightStorage_.data(),
            static_cast<int>(emergencyDryRightStorage_.size()),
            LatencySamples))
        return false;

    sampleRate_ = sampleRate;
    maxBlockSize_ = maxBlockSize;
    nextInputSample_ = 0;
    ready_ = reset();
    return ready_;
}

bool RealtimeVocalCorrectionEngine::reset()
{
    if (sampleRate_ <= 0.0f || maxBlockSize_ < 1)
        return false;
    if (!analysis_.reset(0) || !left_.pipeline.reset(0) ||
        !right_.pipeline.reset(0))
        return false;
    emergencyDryLeftDelay_.reset();
    emergencyDryRightDelay_.reset();
    nextInputSample_ = 0;
    emergencyMode_ = false;
    return true;
}

bool RealtimeVocalCorrectionEngine::process(
    const float* inputLeft,
    const float* inputRight,
    int sampleCount,
    const VocalCorrectionAnalysisDriver::Settings& analysisSettings,
    const CorrectionMixStage::Settings& mixSettings,
    float* outputLeft,
    float* outputRight)
{
    if (!ready_ || !inputLeft || !inputRight || !outputLeft || !outputRight ||
        sampleCount < 1 || sampleCount > maxBlockSize_)
        return false;

    // Copy both inputs before writing either output: MPC commonly runs in-place.
    double leftEnergy = 0.0;
    double rightEnergy = 0.0;
    double monoEnergy = 0.0;
    for (int i = 0; i < sampleCount; ++i)
    {
        const float left = std::isfinite(inputLeft[i]) ? inputLeft[i] : 0.0f;
        const float right = std::isfinite(inputRight[i]) ? inputRight[i] : 0.0f;
        inputLeftScratch_[static_cast<std::size_t>(i)] = left;
        inputRightScratch_[static_cast<std::size_t>(i)] = right;
        // Halve before adding: two large finite channels must not overflow
        // merely while forming the linked analysis signal.
        const float mono = 0.5f * left + 0.5f * right;
        monoScratch_[static_cast<std::size_t>(i)] = mono;
        leftEnergy += static_cast<double>(left) * left;
        rightEnergy += static_cast<double>(right) * right;
        monoEnergy += static_cast<double>(mono) * mono;
    }

    // Keep an independent fixed-latency dry path advancing on every callback.
    // It is used only if a channel pipeline rejects a block before updating
    // its own delayed-dry scratch, so no stale or undelayed samples escape.
    emergencyDryLeftDelay_.process(
        inputLeftScratch_.data(), emergencyDryLeftScratch_.data(), sampleCount);
    emergencyDryRightDelay_.process(
        inputRightScratch_.data(), emergencyDryRightScratch_.data(), sampleCount);

    // Stay on the independent delayed-dry path after an internal reset failure.
    if (emergencyMode_)
    {
        for (int i = 0; i < sampleCount; ++i)
        {
            outputLeft[i] = emergencyDryLeftScratch_[static_cast<std::size_t>(i)];
            outputRight[i] = emergencyDryRightScratch_[static_cast<std::size_t>(i)];
        }
        nextInputSample_ += static_cast<std::uint64_t>(sampleCount);
        return true;
    }

    const auto publishEmergencyDry = [&]() -> bool
    {
        for (int i = 0; i < sampleCount; ++i)
        {
            outputLeft[i] = emergencyDryLeftScratch_[static_cast<std::size_t>(i)];
            outputRight[i] = emergencyDryRightScratch_[static_cast<std::size_t>(i)];
        }
        nextInputSample_ += static_cast<std::uint64_t>(sampleCount);
        emergencyMode_ = true;
        return true;
    };

    // Avoid losing a centred vocal when stereo channels are polarity-inverted.
    const double strongerChannel = std::max(leftEnergy, rightEnergy);
    if (monoEnergy < strongerChannel * 0.25)
    {
        const auto& selected = leftEnergy >= rightEnergy
            ? inputLeftScratch_ : inputRightScratch_;
        for (int i = 0; i < sampleCount; ++i)
            monoScratch_[static_cast<std::size_t>(i)] =
                selected[static_cast<std::size_t>(i)];
    }

    auto analysis = analysis_.processBlock(
        monoScratch_.data(), sampleCount, nextInputSample_, sampleRate_,
        analysisSettings, marks_.data(), static_cast<int>(marks_.size()));

    if (!analysis.valid && analysis.markOverflow)
    {
        left_.pipeline.resetPitchTracking();
        right_.pipeline.resetPitchTracking();
    }
    else if (!analysis.valid)
    {
        // Restart at this block boundary and retry the same input block.
        if (!analysis_.reset(nextInputSample_) ||
            !left_.pipeline.resetRendererAt(nextInputSample_) ||
            !right_.pipeline.resetRendererAt(nextInputSample_))
            return publishEmergencyDry();
        analysis = analysis_.processBlock(
            monoScratch_.data(), sampleCount, nextInputSample_, sampleRate_,
            analysisSettings, marks_.data(), static_cast<int>(marks_.size()));
        if (!analysis.valid)
        {
            // Keep the host's fixed latency even if pitch analysis cannot
            // recover for this block. Reset the analysis timeline and render
            // a delayed-dry block through the normal mix path instead of
            // returning false (which would make the plugin copy undelayed
            // input in its host-level emergency fallback).
            if (!analysis_.reset(nextInputSample_) ||
                !left_.pipeline.resetRendererAt(nextInputSample_) ||
                !right_.pipeline.resetRendererAt(nextInputSample_))
                return publishEmergencyDry();

            const auto leftDry = left_.pipeline.processBlock(
                analysis_.timeline(), inputLeftScratch_.data(), sampleCount,
                nextInputSample_, nullptr, 0, sampleRate_, mixSettings,
                left_.output.data());
            const auto rightDry = right_.pipeline.processBlock(
                analysis_.timeline(), inputRightScratch_.data(), sampleCount,
                nextInputSample_, nullptr, 0, sampleRate_, mixSettings,
                right_.output.data());
            bool dryOutputFinite = leftDry.valid && rightDry.valid;
            if (dryOutputFinite)
            {
                for (int i = 0; i < sampleCount; ++i)
                {
                    dryOutputFinite =
                        dryOutputFinite &&
                        std::isfinite(left_.output[static_cast<std::size_t>(i)]) &&
                        std::isfinite(right_.output[static_cast<std::size_t>(i)]);
                }
            }

            if (dryOutputFinite)
            {
                for (int i = 0; i < sampleCount; ++i)
                {
                    outputLeft[i] = left_.output[static_cast<std::size_t>(i)];
                    outputRight[i] = right_.output[static_cast<std::size_t>(i)];
                }
            }
            else
            {
                // The analysis-failure dry retry is still a render path:
                // extreme output gain or a damaged mix state must not leak
                // non-finite samples through this recovery branch either.
                for (int i = 0; i < sampleCount; ++i)
                {
                    outputLeft[i] = emergencyDryLeftScratch_[static_cast<std::size_t>(i)];
                    outputRight[i] = emergencyDryRightScratch_[static_cast<std::size_t>(i)];
                }
                if (!left_.pipeline.resetRendererAt(
                        nextInputSample_ + static_cast<std::uint64_t>(sampleCount)) ||
                    !right_.pipeline.resetRendererAt(
                        nextInputSample_ + static_cast<std::uint64_t>(sampleCount)))
                {
                    nextInputSample_ += static_cast<std::uint64_t>(sampleCount);
                    emergencyMode_ = true;
                    return true;
                }
            }
            nextInputSample_ += static_cast<std::uint64_t>(sampleCount);
            return true;
        }
    }

    if (analysis.requiresRendererReset)
    {
        left_.pipeline.resetPitchTracking();
        right_.pipeline.resetPitchTracking();
    }

    const int markCount = analysis.markOverflow ? 0 : analysis.markCount;
    auto leftResult = left_.pipeline.processBlock(
        analysis_.timeline(), inputLeftScratch_.data(), sampleCount,
        nextInputSample_, marks_.data(), markCount, sampleRate_,
        mixSettings, left_.output.data());
    auto rightResult = right_.pipeline.processBlock(
        analysis_.timeline(), inputRightScratch_.data(), sampleCount,
        nextInputSample_, marks_.data(), markCount, sampleRate_,
        mixSettings, right_.output.data());

    bool renderedOutputFinite = leftResult.valid && rightResult.valid;
    if (renderedOutputFinite)
    {
        for (int i = 0; i < sampleCount; ++i)
        {
            renderedOutputFinite =
                renderedOutputFinite &&
                std::isfinite(left_.output[static_cast<std::size_t>(i)]) &&
                std::isfinite(right_.output[static_cast<std::size_t>(i)]);
        }
    }

    // A finite input can still produce a non-finite wet result after extreme
    // gain or an unexpected renderer intermediate. Never pass NaN/Inf to the
    // host: use the independently advancing, latency-matched dry path and
    // restart wet state at the next block boundary.
    if (!renderedOutputFinite)
    {
        for (int i = 0; i < sampleCount; ++i)
        {
            outputLeft[i] = emergencyDryLeftScratch_[static_cast<std::size_t>(i)];
            outputRight[i] = emergencyDryRightScratch_[static_cast<std::size_t>(i)];
        }
        nextInputSample_ += static_cast<std::uint64_t>(sampleCount);
        if (!analysis_.reset(nextInputSample_) ||
            !left_.pipeline.resetRendererAt(nextInputSample_) ||
            !right_.pipeline.resetRendererAt(nextInputSample_))
            emergencyMode_ = true;
        return true;
    }

    for (int i = 0; i < sampleCount; ++i)
    {
        outputLeft[i] = left_.output[static_cast<std::size_t>(i)];
        outputRight[i] = right_.output[static_cast<std::size_t>(i)];
    }

    nextInputSample_ += static_cast<std::uint64_t>(sampleCount);
    return true;
}

} // namespace tunex
