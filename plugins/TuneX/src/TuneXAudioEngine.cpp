#include "TuneXAudioEngine.h"

#include "dsp/PitchRatioMapper.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <new>

namespace
{
constexpr int kHistoryCapacity = 16384;
constexpr int kOverlapCapacity = 32768;
constexpr int kEventCapacity = 1024;
constexpr int kControlCapacity = 64;
constexpr float kMinimumVocalFrequencyHz = 60.0f;
constexpr float kMaximumSupportedSampleRate = 96000.0f;
}

bool TuneXAudioEngine::configureChannel(
    tunex::VocalCorrectionBlockPipeline& pipeline,
    std::vector<float>& history,
    std::vector<float>& overlapSamples,
    std::vector<float>& overlapWeights,
    std::vector<std::uint64_t>& overlapTags,
    std::vector<tunex::PsolaPendingGrainQueue::Event>& eventQueue,
    std::vector<tunex::PsolaPendingGrainQueue::Event>& eventScratch,
    std::vector<std::uint64_t>& synthesisMarks,
    std::vector<std::uint64_t>& sourceCenters,
    std::vector<float>& sourcePeriods,
    std::vector<float>& eventRatios,
    std::vector<float>& grainSamples,
    std::vector<float>& grainWeights,
    std::vector<tunex::PitchRatioTimeline::Control>& controlScratch,
    std::vector<float>& ratioScratch,
    std::vector<float>& markWetScratch,
    std::vector<float>& dryDelay,
    std::vector<float>& dryScratch,
    std::vector<float>& correctedScratch,
    std::vector<float>& wetEnvelope)
{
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
        WetLatencySamples,
        dryScratch.data(), correctedScratch.data(), wetEnvelope.data(),
        maxBlockSize_);
}

bool TuneXAudioEngine::prepare(float sampleRate, int maxBlockSize)
{
    ready_ = false;
    if (!std::isfinite(sampleRate) || sampleRate < 8000.0f ||
        sampleRate > kMaximumSupportedSampleRate ||
        maxBlockSize < 1 || maxBlockSize > 4096)
        return false;

    const int maximumSourcePeriod = static_cast<int>(
        std::ceil(sampleRate / kMinimumVocalFrequencyHz));
    const int maximumHalfWidth = static_cast<int>(std::ceil(
        static_cast<float>(maximumSourcePeriod) /
        tunex::PitchRatioMapper::MinRatio));
    grainCapacity_ = maximumHalfWidth * 2 + 1;
    sampleRate_ = sampleRate;
    maxBlockSize_ = maxBlockSize;

    try
    {
        controlSamples_.assign(kControlCapacity, 0);
        controlRatios_.assign(kControlCapacity, 1.0f);
        controlWet_.assign(kControlCapacity, 0.0f);
        marks_.assign(tunex::VocalCorrectionAnalysisDriver::MaxOutputMarks, 0);
        monoScratch_.assign(maxBlockSize_, 0.0f);

        const auto prepareChannel = [this](auto& history, auto& overlapSamples,
            auto& overlapWeights, auto& overlapTags, auto& eventQueue,
            auto& eventScratch, auto& synthesisMarks, auto& sourceCenters,
            auto& sourcePeriods, auto& eventRatios, auto& grainSamples,
            auto& grainWeights, auto& controlScratch, auto& ratioScratch,
            auto& markWetScratch, auto& dryDelay, auto& dryScratch,
            auto& correctedScratch, auto& wetEnvelope, auto& outputScratch)
        {
            history.assign(kHistoryCapacity, 0.0f);
            overlapSamples.assign(kOverlapCapacity, 0.0f);
            overlapWeights.assign(kOverlapCapacity, 0.0f);
            overlapTags.assign(kOverlapCapacity, 0);
            eventQueue.assign(kEventCapacity, {});
            eventScratch.assign(kEventCapacity, {});
            synthesisMarks.assign(kEventCapacity, 0);
            sourceCenters.assign(kEventCapacity, 0);
            sourcePeriods.assign(kEventCapacity, 0.0f);
            eventRatios.assign(kEventCapacity, 1.0f);
            grainSamples.assign(grainCapacity_, 0.0f);
            grainWeights.assign(grainCapacity_, 0.0f);
            controlScratch.assign(kEventCapacity, {});
            ratioScratch.assign(kEventCapacity, 1.0f);
            markWetScratch.assign(kEventCapacity, 0.0f);
            dryDelay.assign(WetLatencySamples + 1, 0.0f);
            dryScratch.assign(maxBlockSize_, 0.0f);
            correctedScratch.assign(maxBlockSize_, 0.0f);
            wetEnvelope.assign(maxBlockSize_, 0.0f);
            outputScratch.assign(maxBlockSize_, 0.0f);
        };

        prepareChannel(historyL_, overlapSamplesL_, overlapWeightsL_,
            overlapTagsL_, eventQueueL_, eventScratchL_, synthesisMarksL_,
            sourceCentersL_, sourcePeriodsL_, eventRatiosL_, grainSamplesL_,
            grainWeightsL_, controlScratchL_, ratioScratchL_, markWetScratchL_,
            dryDelayL_, dryScratchL_, correctedScratchL_, wetEnvelopeL_,
            outputScratchL_);
        prepareChannel(historyR_, overlapSamplesR_, overlapWeightsR_,
            overlapTagsR_, eventQueueR_, eventScratchR_, synthesisMarksR_,
            sourceCentersR_, sourcePeriodsR_, eventRatiosR_, grainSamplesR_,
            grainWeightsR_, controlScratchR_, ratioScratchR_, markWetScratchR_,
            dryDelayR_, dryScratchR_, correctedScratchR_, wetEnvelopeR_,
            outputScratchR_);
    }
    catch (const std::bad_alloc&)
    {
        return false;
    }

    tunex::VocalCorrectionAnalysisDriver::Settings analysisSettings;
    analysisSettings.minFrequencyHz = kMinimumVocalFrequencyHz;
    analysisSettings.maxFrequencyHz = 1200.0f;
    if (!analysisDriver_.configure(
            controlSamples_.data(), controlRatios_.data(), controlWet_.data(),
            static_cast<int>(controlSamples_.size()), analysisSettings))
        return false;

    if (!configureChannel(leftPipeline_, historyL_, overlapSamplesL_,
            overlapWeightsL_, overlapTagsL_, eventQueueL_, eventScratchL_,
            synthesisMarksL_, sourceCentersL_, sourcePeriodsL_, eventRatiosL_,
            grainSamplesL_, grainWeightsL_, controlScratchL_, ratioScratchL_,
            markWetScratchL_, dryDelayL_, dryScratchL_, correctedScratchL_,
            wetEnvelopeL_) ||
        !configureChannel(rightPipeline_, historyR_, overlapSamplesR_,
            overlapWeightsR_, overlapTagsR_, eventQueueR_, eventScratchR_,
            synthesisMarksR_, sourceCentersR_, sourcePeriodsR_, eventRatiosR_,
            grainSamplesR_, grainWeightsR_, controlScratchR_, ratioScratchR_,
            markWetScratchR_, dryDelayR_, dryScratchR_, correctedScratchR_,
            wetEnvelopeR_))
        return false;

    if (!analysisDriver_.reset(0) ||
        !leftPipeline_.reset(0) || !rightPipeline_.reset(0))
        return false;

    absoluteSample_ = 0;
    ready_ = true;
    return true;
}

void TuneXAudioEngine::reset()
{
    if (!ready_)
        return;
    analysisDriver_.reset(absoluteSample_);
    leftPipeline_.reset(absoluteSample_);
    rightPipeline_.reset(absoluteSample_);
}

bool TuneXAudioEngine::process(
    const float* inputLeft,
    const float* inputRight,
    int numInputs,
    int numFrames,
    float sampleRate,
    float* outputLeft,
    float* outputRight,
    int numOutputs,
    const Settings& settings)
{
    if (!ready_ || !inputLeft || !outputLeft || numFrames < 1 ||
        numFrames > maxBlockSize_ || numInputs < 1 || numOutputs < 1 ||
        !std::isfinite(sampleRate) ||
        std::fabs(sampleRate - sampleRate_) > 0.01f)
        return false;

    const float* rightInput = (numInputs > 1 && inputRight)
        ? inputRight : inputLeft;
    const bool stereoOutput = numOutputs > 1 && outputRight;

    double leftEnergy = 0.0;
    double rightEnergy = 0.0;
    if (numInputs > 1 && inputRight)
    {
        for (int i = 0; i < numFrames; ++i)
        {
            leftEnergy += static_cast<double>(inputLeft[i]) * inputLeft[i];
            rightEnergy += static_cast<double>(rightInput[i]) * rightInput[i];
        }
    }
    const float* analysisInput =
        rightEnergy > leftEnergy ? rightInput : inputLeft;
    for (int i = 0; i < numFrames; ++i)
        monoScratch_[i] = analysisInput[i];

    auto analysis = analysisDriver_.processBlock(
        monoScratch_.data(), numFrames, absoluteSample_, sampleRate_,
        settings.analysis, marks_.data(), static_cast<int>(marks_.size()));

    if (!analysis.valid && !analysis.markOverflow)
    {
        analysisDriver_.reset(absoluteSample_);
        leftPipeline_.resetRendererAt(absoluteSample_);
        rightPipeline_.resetRendererAt(absoluteSample_);
        analysis = analysisDriver_.processBlock(
            monoScratch_.data(), numFrames, absoluteSample_, sampleRate_,
            settings.analysis, marks_.data(), static_cast<int>(marks_.size()));
    }

    if (analysis.requiresRendererReset || analysis.markOverflow)
    {
        leftPipeline_.resetPitchTracking();
        rightPipeline_.resetPitchTracking();
    }

    const int markCount = analysis.markOverflow ? 0 : analysis.markCount;
    auto leftResult = leftPipeline_.processBlock(
        analysisDriver_.timeline(), inputLeft, numFrames, absoluteSample_,
        marks_.data(), markCount, sampleRate_, settings.mix, outputScratchL_.data());

    auto rightResult = rightPipeline_.processBlock(
        analysisDriver_.timeline(), rightInput, numFrames, absoluteSample_,
        marks_.data(), markCount, sampleRate_, settings.mix, outputScratchR_.data());

    if (!leftResult.valid || !rightResult.valid)
    {
        // The dry delay is advanced before any renderer failure is reported.
        // Fall back to its latency-aligned output and restart PSOLA at the next
        // block boundary, without allocating or blocking in the audio thread.
        for (int i = 0; i < numFrames; ++i)
        {
            outputScratchL_[i] = dryScratchL_[i];
            outputScratchR_[i] = dryScratchR_[i];
        }
        const std::uint64_t nextSample =
            absoluteSample_ + static_cast<std::uint64_t>(numFrames);
        analysisDriver_.reset(nextSample);
        leftPipeline_.resetRendererAt(nextSample);
        rightPipeline_.resetRendererAt(nextSample);
    }

    for (int i = 0; i < numFrames; ++i)
    {
        outputLeft[i] = outputScratchL_[i];
        if (stereoOutput)
            outputRight[i] = outputScratchR_[i];
    }

    absoluteSample_ += static_cast<std::uint64_t>(numFrames);
    return true;
}
