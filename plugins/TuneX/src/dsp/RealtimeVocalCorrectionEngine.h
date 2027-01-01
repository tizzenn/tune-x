#pragma once

#include "VocalCorrectionAnalysisDriver.h"
#include "VocalCorrectionBlockPipeline.h"

#include <cstdint>
#include <vector>

namespace tunex
{

// Stereo-linked real-time wrapper. Pitch/region analysis is shared between
// channels; each channel has an independent PSOLA history and latency line.
// All dynamic storage is allocated in prepare(), never in process().
class RealtimeVocalCorrectionEngine
{
public:
    static constexpr int LatencySamples = 2048;
    static constexpr float MinimumVoiceHz = 60.0f;
    static constexpr float MaximumSupportedSampleRate = 48000.0f;

    bool prepare(float sampleRate, int maxBlockSize);
    bool reset();

    bool process(const float* inputLeft,
                 const float* inputRight,
                 int sampleCount,
                 const VocalCorrectionAnalysisDriver::Settings& analysisSettings,
                 const CorrectionMixStage::Settings& mixSettings,
                 float* outputLeft,
                 float* outputRight);

    bool ready() const { return ready_; }
    int latencySamples() const { return ready_ ? LatencySamples : 0; }
    std::uint64_t nextInputSample() const { return nextInputSample_; }

private:
    struct Channel
    {
        bool configure(int maxBlockSize, int grainCapacity,
                       int overlapCapacity, int historyCapacity);

        VocalCorrectionBlockPipeline pipeline;
        std::vector<float> history;
        std::vector<float> overlapSamples;
        std::vector<float> overlapWeights;
        std::vector<std::uint64_t> overlapTags;
        std::vector<PsolaPendingGrainQueue::Event> eventQueue;
        std::vector<PsolaPendingGrainQueue::Event> eventScratch;
        std::vector<std::uint64_t> synthesisMarks;
        std::vector<std::uint64_t> sourceCenters;
        std::vector<float> sourcePeriods;
        std::vector<float> eventRatios;
        std::vector<float> grainSamples;
        std::vector<float> grainWeights;
        std::vector<PitchRatioTimeline::Control> controlScratch;
        std::vector<float> ratioScratch;
        std::vector<float> markWetScratch;
        std::vector<float> dryDelay;
        std::vector<float> dryScratch;
        std::vector<float> correctedScratch;
        std::vector<float> wetEnvelopeScratch;
        std::vector<float> output;
    };

    float sampleRate_ = 0.0f;
    int maxBlockSize_ = 0;
    std::uint64_t nextInputSample_ = 0;
    bool ready_ = false;
    bool emergencyMode_ = false;

    VocalCorrectionAnalysisDriver analysis_;
    std::vector<std::uint64_t> controlSamples_;
    std::vector<float> controlRatios_;
    std::vector<float> controlWet_;
    std::vector<std::uint64_t> marks_;
    std::vector<float> monoScratch_;
    std::vector<float> inputLeftScratch_;
    std::vector<float> inputRightScratch_;
    // Independent continuously-running dry delays provide a latency-safe
    // emergency path if either channel pipeline rejects a block before its
    // own delay line has advanced.
    DryDelayLine emergencyDryLeftDelay_;
    DryDelayLine emergencyDryRightDelay_;
    std::vector<float> emergencyDryLeftStorage_;
    std::vector<float> emergencyDryRightStorage_;
    std::vector<float> emergencyDryLeftScratch_;
    std::vector<float> emergencyDryRightScratch_;
    Channel left_;
    Channel right_;
};

} // namespace tunex
