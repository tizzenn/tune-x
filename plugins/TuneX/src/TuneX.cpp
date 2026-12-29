// TUNE-X — initial MPC effect scaffold.
//
/*
 * This is deliberately a transparent pass-through scaffold, NOT a pitch
 * corrector yet. It establishes the MPC effect entry point and parameter
 * contract so the project can be built and validated before DSP is added.
 */

#include "mpc_plugin.h"

#include <cmath>

class TuneX : public mpc::Plugin
{
public:
    enum Params
    {
        kMode,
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
        info.tailSamples = 0;
        return info;
    }

    TuneX() : mpc::Plugin(makeInfo())
    {
        using namespace mpc;

        addParam(choiceParam("mode", "Mode",
            {"Musical", "Melodic", "Hard Tune"}, 0));

        addParam(floatParam("strength", "Strength", 0.0f, 100.0f, 85.0f, "%", 0));
        addParam(floatParam("speed", "Speed", 0.0f, 100.0f, 20.0f, "%", 0));
        addParam(floatParam("humanize", "Humanize", 0.0f, 100.0f, 15.0f, "%", 0));

        // 50% is the neutral point for the eventual formant-preservation control.
        addParam(floatParam("formant", "Formant", 0.0f, 100.0f, 50.0f, "%", 0));
        addParam(floatParam("mix", "Mix", 0.0f, 100.0f, 100.0f, "%", 0));
        addParam(floatParam("output", "Output", -24.0f, 12.0f, 0.0f, "dB", 1));

        addParam(choiceParam("key", "Key",
            {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"}, 0));
        addParam(choiceParam("scale", "Scale",
            {"Chromatic", "Major", "Minor", "Harmonic Minor", "Melodic Minor", "Custom"}, 0));
        addParam(boolParam("bypass", "Bypass", true));

        addParam(floatParam("transition", "Transition", 0.0f, 100.0f, 50.0f, "%", 0));
        addParam(floatParam("vibrato", "Vibrato", 0.0f, 100.0f, 50.0f, "%", 0));
        addParam(floatParam("detection", "Detection", 0.0f, 100.0f, 50.0f, "%", 0));
        addParam(floatParam("tracking", "Tracking", 0.0f, 100.0f, 50.0f, "%", 0));
        addParam(choiceParam("vocalrange", "Vocal Range",
            {"Low", "Mid", "High", "Full"}, 3));
        addParam(floatParam("reference", "Reference", 400.0f, 480.0f, 440.0f, "Hz", 1));
        addParam(floatParam("finetune", "Fine Tune", -100.0f, 100.0f, 0.0f, "cents", 0));
        addParam(floatParam("formantshift", "Formant Shift", -12.0f, 12.0f, 0.0f, "st", 1));

        if (numParams() != kNumParams)
            mpc::log("TUNE-X: parameter count mismatch");
    }

    void process(mpc::ProcessContext& ctx) override
    {
        // Temporary transparent pass-through. The pitch detector and correction
        // engine will replace this section after the DSP modules are implemented.
        const float* inL = ctx.inputs[0];
        const float* inR = ctx.numInputs > 1 ? ctx.inputs[1] : ctx.inputs[0];
        float* outL = ctx.outputs[0];
        float* outR = ctx.numOutputs > 1 ? ctx.outputs[1] : ctx.outputs[0];

        const bool bypass = getBool(kBypass);
        const float gain = bypass
            ? 1.0f
            : std::pow(10.0f, get(kOutput) / 20.0f);

        for (int i = 0; i < ctx.numFrames; ++i)
        {
            const float left = inL[i] * gain;
            const float right = inR[i] * gain;
            outL[i] = left;
            if (ctx.numOutputs > 1)
                outR[i] = right;
        }
    }
};

MPC_PLUGIN_ENTRY(TuneX)
