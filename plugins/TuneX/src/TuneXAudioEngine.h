#pragma once

#include "dsp/VocalCorrectionAnalysisDriver.h"
#include "dsp/VocalCorrectionBlockPipeline.h"

#include <cstdint>
#include <vector>

class TuneXAudioEngine
{
public:
    static constexpr int WetLatencySamples = 2048;

    struct Settings
    {
        tunex::VocalCorrectionAnalysisDriver::Settings analysis{};
        tunex::CorrectionMixStage::Settings mix{};
    };

    bool prepare(float sampleRate, int maxBlockSize);
    void reset();
    bool process(const float* inputLeft,
                 const float* inputRight,
                 int numInputs,
                 int numFrames,
                 float sampleRate,
                 float* outputLeft,
                 float* outputRight,
                 int numOutputs,
                 const Settings& settings);

    int latencySamples() const { return WetLatencySamples; }
    bool isReady() const { return ready_; }

private:
    bool configureChannel(tunex::VocalCorrectionBlockPipeline& pipeline,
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
                          std::vector<float>& wetEnvelope);

    float sampleRate_ = 0.0f;
    int maxBlockSize_ = 0;
    int grainCapacity_ = 0;
    std::uint64_t absoluteSample_ = 0;
    bool ready_ = false;

    tunex::VocalCorrectionAnalysisDriver analysisDriver_;

    std::vector<std::uint64_t> controlSamples_;
    std::vector<float> controlRatios_;
    std::vector<float> controlWet_;
    std::vector<std::uint64_t> marks_;
    std::vector<float> monoScratch_;

    tunex::VocalCorrectionBlockPipeline leftPipeline_;
    tunex::VocalCorrectionBlockPipeline rightPipeline_;

    std::vector<float> historyL_, historyR_;
    std::vector<float> overlapSamplesL_, overlapSamplesR_;
    std::vector<float> overlapWeightsL_, overlapWeightsR_;
    std::vector<std::uint64_t> overlapTagsL_, overlapTagsR_;
    std::vector<tunex::PsolaPendingGrainQueue::Event> eventQueueL_, eventQueueR_;
    std::vector<tunex::PsolaPendingGrainQueue::Event> eventScratchL_, eventScratchR_;
    std::vector<std::uint64_t> synthesisMarksL_, synthesisMarksR_;
    std::vector<std::uint64_t> sourceCentersL_, sourceCentersR_;
    std::vector<float> sourcePeriodsL_, sourcePeriodsR_;
    std::vector<float> eventRatiosL_, eventRatiosR_;
    std::vector<float> grainSamplesL_, grainSamplesR_;
    std::vector<float> grainWeightsL_, grainWeightsR_;
    std::vector<tunex::PitchRatioTimeline::Control> controlScratchL_, controlScratchR_;
    std::vector<float> ratioScratchL_, ratioScratchR_;
    std::vector<float> markWetScratchL_, markWetScratchR_;
    std::vector<float> dryDelayL_, dryDelayR_;
    std::vector<float> dryScratchL_, dryScratchR_;
    std::vector<float> correctedScratchL_, correctedScratchR_;
    std::vector<float> wetEnvelopeL_, wetEnvelopeR_;
    std::vector<float> outputScratchL_, outputScratchR_;
};
