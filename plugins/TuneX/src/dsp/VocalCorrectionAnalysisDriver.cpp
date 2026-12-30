#include "VocalCorrectionAnalysisDriver.h"
#include "DetectionProfile.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace tunex
{

bool VocalCorrectionAnalysisDriver::configure(
    std::uint64_t* controlSamples,
    float* controlRatios,
    float* controlWet,
    int controlCapacity,
    const Settings& settings)
{
    configured_ = false;
    if (!std::isfinite(settings.minFrequencyHz) ||
        !std::isfinite(settings.maxFrequencyHz) ||
        !std::isfinite(settings.detectionPercent) ||
        settings.detectionPercent < 0.0f || settings.detectionPercent > 100.0f ||
        settings.minFrequencyHz < 40.0f ||
        settings.maxFrequencyHz <= settings.minFrequencyHz ||
        settings.maxFrequencyHz > 2000.0f ||
        !pipeline_.configure(controlSamples, controlRatios, controlWet,
                             controlCapacity))
        return false;

    featureExtractor_.reset();
    scheduler_.reset();
    featureHopFill_ = 0;
    featureHistoryStart_ = 0;
    featureHistoryCount_ = 0;
    initialized_ = false;
    configured_ = true;
    return true;
}

bool VocalCorrectionAnalysisDriver::reset(std::uint64_t firstInputSample)
{
    if (!configured_)
        return false;
    scheduler_.reset();
    featureExtractor_.reset();
    pipeline_.reset();
    featureHopFill_ = 0;
    featureHopStartSample_ = firstInputSample;
    featureHistoryStart_ = 0;
    featureHistoryCount_ = 0;
    expectedInputSample_ = firstInputSample;
    streamStartSample_ = firstInputSample;
    activeSampleRate_ = 0.0f;
    initialized_ = true;
    return true;
}

void VocalCorrectionAnalysisDriver::pushFeature(
    const CorrectionFeatureExtractor::Features& feature)
{
    int slot = 0;
    if (featureHistoryCount_ < FeatureHistorySize)
    {
        slot = (featureHistoryStart_ + featureHistoryCount_) %
               FeatureHistorySize;
        ++featureHistoryCount_;
    }
    else
    {
        slot = featureHistoryStart_;
        featureHistoryStart_ = (featureHistoryStart_ + 1) %
                               FeatureHistorySize;
    }
    featureHistory_[slot] = feature;
}

bool VocalCorrectionAnalysisDriver::findFeatureBracket(
    std::uint64_t centerSample,
    CorrectionFeatureExtractor::Features& before,
    CorrectionFeatureExtractor::Features& after) const
{
    bool foundBefore = false;
    bool foundAfter = false;
    for (int i = 0; i < featureHistoryCount_; ++i)
    {
        const int slot = (featureHistoryStart_ + i) % FeatureHistorySize;
        const auto& feature = featureHistory_[slot];
        if (!feature.timingValid)
            continue;

        if (feature.centerSample <= centerSample &&
            (!foundBefore || feature.centerSample > before.centerSample))
        {
            before = feature;
            foundBefore = true;
        }
        if (feature.centerSample >= centerSample &&
            (!foundAfter || feature.centerSample < after.centerSample))
        {
            after = feature;
            foundAfter = true;
        }
    }

    return foundBefore && foundAfter &&
           before.centerSample <= centerSample &&
           after.centerSample >= centerSample &&
           before.centerSample != after.centerSample;
}

VocalCorrectionAnalysisDriver::Output
VocalCorrectionAnalysisDriver::processBlock(
    const float* monoInput,
    int sampleCount,
    std::uint64_t firstInputSample,
    float sampleRate,
    const Settings& settings,
    std::uint64_t* outputMarks,
    int outputMarkCapacity)
{
    Output output;
    if (!configured_ || !initialized_ || !monoInput || !outputMarks ||
        sampleCount < 1 || outputMarkCapacity < 0 ||
        !std::isfinite(sampleRate) || sampleRate < 8000.0f ||
        sampleRate > 192000.0f ||
        !std::isfinite(settings.minFrequencyHz) ||
        !std::isfinite(settings.maxFrequencyHz) ||
        !std::isfinite(settings.detectionPercent) ||
        settings.detectionPercent < 0.0f || settings.detectionPercent > 100.0f ||
        settings.minFrequencyHz < 40.0f ||
        settings.maxFrequencyHz <= settings.minFrequencyHz ||
        settings.maxFrequencyHz > 2000.0f ||
        firstInputSample > std::numeric_limits<std::uint64_t>::max() -
                               static_cast<std::uint64_t>(sampleCount))
        return output;

    if (firstInputSample != expectedInputSample_ ||
        (activeSampleRate_ > 0.0f &&
         std::fabs(activeSampleRate_ - sampleRate) > 0.01f))
    {
        output.requiresRendererReset = true;
        return output;
    }

    if (activeSampleRate_ == 0.0f)
        activeSampleRate_ = sampleRate;

    int emittedMarks = 0;
    for (int i = 0; i < sampleCount; ++i)
    {
        const std::uint64_t absoluteSample =
            firstInputSample + static_cast<std::uint64_t>(i);
        const float sample = std::isfinite(monoInput[i])
            ? monoInput[i] : 0.0f;

        featureHop_[featureHopFill_++] = sample;
        if (featureHopFill_ == AnalysisScheduler::kDefaultHopSize)
        {
            const auto feature = featureExtractor_.processHopAt(
                featureHop_, featureHopFill_, sampleRate, settings.features,
                featureHopStartSample_);
            pushFeature(feature);
            featureHopStartSample_ = absoluteSample + 1;
            featureHopFill_ = 0;
        }

        AnalysisScheduler::WindowTiming timing;
        if (!scheduler_.push(sample, &timing))
            continue;

        if (!scheduler_.copyWindow(analysisWindow_,
                                   AnalysisScheduler::kMaxWindowSize))
            continue;

        timing.startSample += streamStartSample_;
        timing.centerSample += streamStartSample_;
        timing.endSample += streamStartSample_;

        const auto pitch = yin_.estimate(
            analysisWindow_, scheduler_.windowSize(), sampleRate,
            settings.minFrequencyHz, settings.maxFrequencyHz,
            yinThresholdForDetectionPercent(settings.detectionPercent));

        CorrectionFeatureExtractor::Features before;
        CorrectionFeatureExtractor::Features after;
        if (!findFeatureBracket(timing.centerSample, before, after))
        {
            output.requiresRendererReset = true;
            pipeline_.reset();
            continue;
        }

        auto regionSettings = settings.region;
        regionSettings.minPitchConfidence =
            minPitchConfidenceForDetectionPercent(settings.detectionPercent);
        const auto frame = pipeline_.process(
            analysisWindow_, scheduler_.windowSize(), sampleRate,
            pitch, timing, before, after,
            1000.0f * static_cast<float>(scheduler_.hopSize()) / sampleRate,
            regionSettings, settings.pitch,
            markScratch_, MaxOutputMarks);

        ++output.analysisFrames;
        if (!frame.valid)
        {
            output.requiresRendererReset = true;
            pipeline_.reset();
            continue;
        }
        if (frame.requiresRendererReset)
            output.requiresRendererReset = true;

        if (frame.markCount > outputMarkCapacity - emittedMarks)
        {
            output.markOverflow = true;
            output.requiresRendererReset = true;
            pipeline_.reset();
            emittedMarks = 0;
            break;
        }

        for (int mark = 0; mark < frame.markCount; ++mark)
            outputMarks[emittedMarks++] = markScratch_[mark];
    }

    expectedInputSample_ = firstInputSample +
                           static_cast<std::uint64_t>(sampleCount);
    output.valid = !output.markOverflow;
    output.markCount = emittedMarks;
    output.nextInputSample = expectedInputSample_;
    return output;
}

} // namespace tunex
