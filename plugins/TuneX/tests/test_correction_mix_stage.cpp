#include "../src/dsp/CorrectionMixStage.h"

#include <cmath>
#include <cstdio>
#include <limits>
#include <vector>

int main()
{
    tunex::CorrectionMixStage stage;
    tunex::CorrectionMixStage::Settings settings;
    constexpr float sampleRate = 48000.0f;
    int failures = 0;
    const auto check = [&failures](bool ok, const char* name)
    {
        std::printf("%s %s\n", ok ? "PASS" : "FAIL", name);
        if (!ok) ++failures;
    };

    std::vector<float> dry(512, 0.25f), wet(512, 0.75f), out(512, 0.0f);
    settings.userMix = 0.0f;
    settings.smoothingMs = 0.0f;
    stage.process(dry.data(), wet.data(), out.data(), 512, sampleRate, 1.0f, settings);
    bool dryExact = true;
    for (float sample : out) dryExact = dryExact && std::fabs(sample - 0.25f) < 1.0e-6f;
    check(dryExact, "Mix zero is transparent dry");

    settings.userMix = 1.0f;
    stage.process(dry.data(), wet.data(), out.data(), 512, sampleRate, 1.0f, settings);
    bool wetExact = true;
    for (float sample : out) wetExact = wetExact && std::fabs(sample - 0.75f) < 1.0e-6f;
    check(wetExact, "full Mix and full region amount select corrected signal");

    settings.bypass = true;
    stage.process(dry.data(), wet.data(), out.data(), 512, sampleRate, 1.0f, settings);
    dryExact = true;
    for (float sample : out) dryExact = dryExact && std::fabs(sample - 0.25f) < 1.0e-6f;
    check(dryExact, "bypass selects dry signal");

    settings.bypass = false;
    settings.userMix = 1.0f;
    settings.outputGain = 1.0f;
    settings.smoothingMs = 5.0f;
    stage.reset(0.0f);
    stage.process(dry.data(), wet.data(), out.data(), 1, sampleRate, 1.0f, settings);
    const float first = out[0];
    stage.process(dry.data(), wet.data(), out.data(), 1, sampleRate, 1.0f, settings);
    check(out[0] >= first && out[0] <= 0.75f, "wet transition is monotonic across block boundaries");

    settings.outputGain = 0.5f;
    settings.smoothingMs = 0.0f;
    stage.process(dry.data(), wet.data(), out.data(), 512, sampleRate, 1.0f, settings);
    check(std::fabs(out.back() - 0.375f) < 1.0e-6f, "output gain is independent of Mix");

    settings.outputGain = 1.0f;
    settings.smoothingMs = 0.0f;
    settings.userMix = 1.0f;
    stage.reset(0.0f);
    float wetEnvelope[4] = {0.0f, 0.5f, 1.0f, 0.25f};
    float shortDry[4] = {0.25f, 0.25f, 0.25f, 0.25f};
    float shortWet[4] = {0.75f, 0.75f, 0.75f, 0.75f};
    float shortOut[4]{};
    stage.processWithWetEnvelope(shortDry, shortWet, shortOut, 4,
                                  sampleRate, wetEnvelope, settings);
    check(std::fabs(shortOut[0] - 0.25f) < 1.0e-6f &&
              std::fabs(shortOut[1] - 0.5f) < 1.0e-6f &&
              std::fabs(shortOut[2] - 0.75f) < 1.0e-6f &&
              std::fabs(shortOut[3] - 0.375f) < 1.0e-6f,
          "per-sample wet envelope follows consonant protection within a block");

    settings.bypass = true;
    stage.reset(1.0f);
    stage.processWithWetEnvelope(shortDry, shortWet, shortOut, 4,
                                  sampleRate, wetEnvelope, settings);
    bool envelopeBypassDry = true;
    for (float sample : shortOut)
        envelopeBypassDry = envelopeBypassDry &&
            std::fabs(sample - 0.25f) < 1.0e-6f;
    check(envelopeBypassDry, "per-sample wet envelope respects global bypass");

    // Opposite-sign finite extremes must not overflow in the interpolation
    // when the wet amount is zero or between the two endpoints.
    const float extreme = std::numeric_limits<float>::max();
    float extremeDry[2] = {extreme, extreme};
    float extremeWet[2] = {-extreme, -extreme};
    float extremeOut[2]{};
    settings.bypass = false;
    settings.userMix = 0.0f;
    settings.outputGain = 1.0f;
    settings.smoothingMs = 0.0f;
    stage.reset(0.0f);
    stage.process(extremeDry, extremeWet, extremeOut, 2,
                  sampleRate, 1.0f, settings);
    check(std::isfinite(extremeOut[0]) && extremeOut[0] == extreme &&
              std::isfinite(extremeOut[1]) && extremeOut[1] == extreme,
          "zero wet mix preserves extreme finite dry samples without intermediate overflow");

    settings.userMix = 1.0f;
    stage.reset(0.5f);
    const float halfWet[2] = {0.5f, 0.5f};
    stage.processWithWetEnvelope(extremeDry, extremeWet, extremeOut, 2,
                                  sampleRate, halfWet, settings);
    check(std::isfinite(extremeOut[0]) && extremeOut[0] == 0.0f &&
              std::isfinite(extremeOut[1]) && extremeOut[1] == 0.0f,
          "per-sample half mix safely interpolates opposite-sign finite extremes");

    stage.reset(1.0f);
    stage.process(extremeDry, extremeWet, extremeOut, 2,
                  sampleRate, 1.0f, settings);
    check(std::isfinite(extremeOut[0]) && extremeOut[0] == -extreme &&
              std::isfinite(extremeOut[1]) && extremeOut[1] == -extreme,
          "full wet mix selects extreme finite corrected samples without intermediate overflow");

    stage.reset(0.0f);
    stage.process(extremeDry, extremeWet, extremeOut, 2,
                  sampleRate, 0.5f, settings);
    check(std::isfinite(extremeOut[0]) && extremeOut[0] == 0.0f &&
              std::isfinite(extremeOut[1]) && extremeOut[1] == 0.0f,
          "block-level half mix safely interpolates opposite-sign finite extremes");

    bool fullMixSweepFinite = true;
    bool fullMixSweepBounded = true;
    float sweepDry[1] = {extreme};
    float sweepWet[1] = {-extreme};
    float sweepOut[1] = {};
    for (int percent = 0; percent <= 100; ++percent)
    {
        settings.userMix = static_cast<float>(percent) * 0.01f;
        stage.reset(0.0f);
        stage.process(sweepDry, sweepWet, sweepOut, 1,
                      sampleRate, 1.0f, settings);
        fullMixSweepFinite = fullMixSweepFinite &&
            std::isfinite(sweepOut[0]);
        fullMixSweepBounded = fullMixSweepBounded &&
            sweepOut[0] <= extreme && sweepOut[0] >= -extreme;
    }
    check(fullMixSweepFinite && fullMixSweepBounded,
          "all 101 block-level Mix positions keep opposite-sign float extrema finite and bounded");

    const float sameSignWet[2] = {extreme, extreme};
    stage.reset(0.5f);
    stage.processWithWetEnvelope(extremeDry, sameSignWet, extremeOut, 2,
                                  sampleRate, halfWet, settings);
    check(std::isfinite(extremeOut[0]) && extremeOut[0] == extreme &&
              std::isfinite(extremeOut[1]) && extremeOut[1] == extreme,
          "midpoint wet mix preserves same-sign maximum finite samples");

    const float sameSignNegativeDry[2] = {-extreme, -extreme};
    stage.reset(0.5f);
    stage.processWithWetEnvelope(sameSignNegativeDry, extremeWet,
                                  extremeOut, 2, sampleRate, halfWet, settings);
    check(std::isfinite(extremeOut[0]) && extremeOut[0] == -extreme &&
              std::isfinite(extremeOut[1]) && extremeOut[1] == -extreme,
          "midpoint wet mix preserves same-sign negative maximum finite samples");

    // Switching bypass while fully wet must crossfade to dry without a discontinuity.
    settings.smoothingMs = 5.0f;
    settings.bypass = true;
    std::vector<float> transitionDry(1200, 0.25f);
    std::vector<float> transitionWet(1200, 0.75f);
    std::vector<float> transitionOut(1200, 0.0f);
    float fullWet[1200];
    for (float& value : fullWet) value = 1.0f;
    stage.reset(1.0f);
    stage.processWithWetEnvelope(
        transitionDry.data(), transitionWet.data(), transitionOut.data(),
        static_cast<int>(transitionOut.size()), sampleRate, fullWet, settings);
    float previous = 0.75f;
    bool monotonicBypass = true;
    for (float value : transitionOut)
    {
        monotonicBypass = monotonicBypass && value <= previous + 1.0e-6f &&
                          value >= 0.25f - 1.0e-6f;
        previous = value;
    }
    check(monotonicBypass && transitionOut.back() < 0.255f,
          "bypass crossfades monotonically from wet to dry");

    std::printf("\n%d failure(s)\n", failures);
    return failures == 0 ? 0 : 1;
}
