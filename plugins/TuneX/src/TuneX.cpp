// TUNE-X — MPC vocal correction effect.
// The real-time stereo analysis/PSOLA engine is connected, but remains
// experimental until CI, ARM32 profiling and hardware listening validation.

#include "mpc_plugin.h"
#include "dsp/CorrectionPresetBank.h"
#include "dsp/RealtimeVocalCorrectionEngine.h"
#include "dsp/DetectionProfile.h"

#include <atomic>
#include <cmath>

class TuneX : public mpc::Plugin
{
public:
    enum Params
    {
        kMode,
        kPreset,
        kStrength,
        kSpeed,
        kHumanize,
        kFormant,
        kMix,
        kOutput,
        kKey,
        kScale,
        kBypass,
        kTransition,
        kVibrato,
        kDetection,
        kDetectionProfile,
        kTracking,
        kVocalRange,
        kReference,
        kFineTune,
        kFormantShift,
        kNumParams
    };

    static mpc::PluginInfo makeInfo()
    {
        mpc::PluginInfo info;
        info.name = "TUNE-X";
        info.vendor = "Tizzenn";
        info.uniqueId = MPC_FOURCC('T', 'x', '0', '1');
        info.version = 100;
        info.isInstrument = false;
        info.numInputs = 2;
        info.numOutputs = 2;
        info.latencySamples = tunex::RealtimeVocalCorrectionEngine::LatencySamples;
        info.tailSamples = 0;
        return info;
    }

    TuneX() : mpc::Plugin(makeInfo())
    {
        using namespace mpc;

        addParam(choiceParam("mode", "Mode",
            {"Musical", "Melodic", "Hard Tune"}, 0));
        addParam(choiceParam("preset", "Preset",
            {"Natural", "Tight", "Strong", "Extreme", "Robot"}, 0));

        // Musical/Natural factory defaults from CorrectionPresetBank.
        addParam(floatParam("strength", "Strength", 0.0f, 100.0f, 55.0f, "%", 0));
        addParam(floatParam("speed", "Speed", 0.0f, 100.0f, 25.0f, "%", 0));
        addParam(floatParam("humanize", "Humanize", 0.0f, 100.0f, 75.0f, "%", 0));

        // 50% is the neutral point for the eventual formant-preservation control.
        addParam(floatParam("formant", "Formant", 0.0f, 100.0f, 50.0f, "%", 0));
        addParam(floatParam("mix", "Mix", 0.0f, 100.0f, 100.0f, "%", 0));
        addParam(floatParam("output", "Output", -24.0f, 12.0f, 0.0f, "dB", 1));

        addParam(choiceParam("key", "Key",
            {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"}, 0));
        addParam(choiceParam("scale", "Scale",
            {"Chromatic", "Major", "Minor", "Harmonic Minor", "Melodic Minor", "Dorian", "Phrygian", "Lydian", "Mixolydian", "Locrian", "Pentatonic", "Major Triad", "Minor Triad", "Root", "Custom"}, 0));
        addParam(boolParam("bypass", "Bypass", false));

        addParam(floatParam("transition", "Transition", 0.0f, 100.0f, 50.0f, "%", 0));
        addParam(floatParam("vibrato", "Vibrato", 0.0f, 100.0f, 50.0f, "%", 0));
        addParam(floatParam("detection", "Detection", 0.0f, 100.0f, 50.0f, "%", 0));
        addParam(choiceParam("detectionprofile", "Detection Profile",
            {"Unworried", "Default", "Selective", "Picky", "Blind", "Custom"}, 1));
        addParam(floatParam("tracking", "Tracking", 0.0f, 100.0f, 50.0f, "%", 0));
        addParam(choiceParam("vocalrange", "Vocal Range",
            {"Very Low", "Low", "Mid", "Mid High", "Very High"}, 2));
        addParam(floatParam("reference", "Reference", 400.0f, 480.0f, 440.0f, "Hz", 1));
        addParam(floatParam("finetune", "Fine Tune", -100.0f, 100.0f, 0.0f, "cents", 0));
        addParam(floatParam("formantshift", "Formant Shift", -12.0f, 12.0f, 0.0f, "st", 1));

        if (numParams() != kNumParams)
            mpc::log("TUNE-X: parameter count mismatch");
    }

    void parameterChanged(int index, float plainValue) override
    {
        (void)plainValue;
        if (index == kDetectionProfile)
        {
            bool expected = false;
            if (!applyingPreset_.compare_exchange_strong(
                    expected, true, std::memory_order_acq_rel))
                return;

            const int profile = getInt(kDetectionProfile);
            if (profile >= 0 && profile < 5)
                set(kDetection, tunex::detectionPercentForProfile(profile));

            applyingPreset_.store(false, std::memory_order_release);
            return;
        }

        if (index == kDetection)
        {
            bool expected = false;
            if (!applyingPreset_.compare_exchange_strong(
                    expected, true, std::memory_order_acq_rel))
                return;
            set(kDetectionProfile, 5); // Manual adjustment becomes Custom.
            applyingPreset_.store(false, std::memory_order_release);
            return;
        }

        if (index != kMode && index != kPreset)
            return;

        bool expected = false;
        if (!applyingPreset_.compare_exchange_strong(
                expected, true, std::memory_order_acq_rel))
            return;

        tunex::CorrectionPresetBank::Values values;
        const auto mode = static_cast<tunex::CorrectionMode>(getInt(kMode));
        const auto preset = static_cast<tunex::CorrectionPreset>(getInt(kPreset));
        if (tunex::CorrectionPresetBank::get(mode, preset, values))
        {
            set(kStrength, values.strengthPercent);
            set(kSpeed, values.speedPercent);
            set(kHumanize, values.humanizePercent);
        }

        applyingPreset_.store(false, std::memory_order_release);
    }

    void prepare(double sampleRate, int maxBlockSize) override
    {
        engineReady_ = std::isfinite(sampleRate) &&
            engine_.prepare(static_cast<float>(sampleRate), maxBlockSize);
        setLatency(engineReady_ ? engine_.latencySamples() : 0);
        if (!engineReady_)
            mpc::log("TUNE-X: realtime correction unavailable for this sample rate/block size");
    }

    void reset() override
    {
        if (engineReady_)
            engineReady_ = engine_.reset();
    }

    void process(mpc::ProcessContext& ctx) override
    {
        if (ctx.numOutputs < 1 || !ctx.outputs || !ctx.outputs[0] ||
            ctx.numFrames < 1)
            return;

        float* outL = ctx.outputs[0];
        float* outR = ctx.numOutputs > 1 && ctx.outputs[1] ? ctx.outputs[1] : outL;
        const float* inL = ctx.numInputs > 0 && ctx.inputs
            ? ctx.inputs[0] : nullptr;
        const float* inR = ctx.numInputs > 1 && ctx.inputs
            ? ctx.inputs[1] : inL;

        if (!inL)
        {
            for (int i = 0; i < ctx.numFrames; ++i)
            {
                outL[i] = 0.0f;
                if (ctx.numOutputs > 1 && ctx.outputs[1]) outR[i] = 0.0f;
            }
            return;
        }
        if (!inR) inR = inL;

        tunex::VocalCorrectionAnalysisDriver::Settings analysis;
        switch (getInt(kVocalRange))
        {
            case 0: analysis.minFrequencyHz = 60.0f; analysis.maxFrequencyHz = 180.0f; break;  // Very Low
            case 1: analysis.minFrequencyHz = 60.0f; analysis.maxFrequencyHz = 300.0f; break;  // Low
            case 2: analysis.minFrequencyHz = 80.0f; analysis.maxFrequencyHz = 500.0f; break;  // Mid
            case 3: analysis.minFrequencyHz = 120.0f; analysis.maxFrequencyHz = 800.0f; break; // Mid High
            default: analysis.minFrequencyHz = 180.0f; analysis.maxFrequencyHz = 1200.0f; break; // Very High
        }

        analysis.pitch.keyRoot = getInt(kKey);
        analysis.pitch.scale = static_cast<tunex::ScaleType>(getInt(kScale));
        analysis.pitch.strengthPercent = get(kStrength);
        analysis.pitch.speedPercent = get(kSpeed);
        analysis.pitch.humanizePercent = get(kHumanize);
        analysis.pitch.trackingPercent = get(kTracking);
        analysis.detectionPercent = get(kDetection);
        analysis.pitch.mode = static_cast<tunex::CorrectionMode>(getInt(kMode));
        analysis.pitch.referenceHz = get(kReference);
        analysis.pitch.fineTuneCents = get(kFineTune);

        tunex::CorrectionMixStage::Settings mix;
        const bool bypass = getBool(kBypass);
        mix.userMix = get(kMix) * 0.01f;
        mix.outputGain = bypass ? 1.0f : std::pow(10.0f, get(kOutput) / 20.0f);
        mix.smoothingMs = 1.0f + get(kTransition) * 0.19f;
        mix.bypass = bypass;

        if (!engineReady_ ||
            !engine_.process(inL, inR, ctx.numFrames, analysis, mix, outL, outR))
        {
            // Safe failure mode: preserve the unprocessed input. Read both
            // channels before writing because the MPC host normally processes
            // in-place.
            for (int i = 0; i < ctx.numFrames; ++i)
            {
                const float left = inL[i];
                const float right = inR[i];
                outL[i] = left;
                if (ctx.numOutputs > 1 && ctx.outputs[1]) outR[i] = right;
            }
        }
    }
private:
    tunex::RealtimeVocalCorrectionEngine engine_;
    bool engineReady_ = false;
    std::atomic<bool> applyingPreset_{false};
};

MPC_PLUGIN_ENTRY(TuneX)
