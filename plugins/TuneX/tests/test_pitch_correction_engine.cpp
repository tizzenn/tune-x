#include "../src/dsp/PitchCorrectionEngine.h"

#include <cstdio>

int main()
{
    int failures = 0;
    auto check = [&failures](bool ok, const char* label)
    {
        std::printf("%s %s\n", ok ? "PASS" : "FAIL", label);
        if (!ok) ++failures;
    };

    tunex::PitchCorrectionEngine engine;

    const auto zero = engine.process(380.0f, 0, tunex::ScaleType::Major,
                                     0.0f, 100.0f, tunex::CorrectionMode::HardTune,
                                     11.6f);
    check(zero.valid && zero.unsmoothedCorrectionCents == 0.0f &&
          zero.correctionCents == 0.0f,
          "zero Strength disables pitch correction");

    engine.reset();
    const auto full = engine.process(380.0f, 0, tunex::ScaleType::Major,
                                     100.0f, 100.0f, tunex::CorrectionMode::HardTune,
                                     11.6f);
    check(full.valid && full.targetFrequencyHz > 380.0f &&
          full.unsmoothedCorrectionCents > 0.0f &&
          full.correctionCents > 0.0f,
          "full Strength requests the complete correction");

    const float slow = tunex::PitchCorrectionEngine::timeConstantForSpeed(
        20.0f, tunex::CorrectionMode::Musical);
    const float fast = tunex::PitchCorrectionEngine::timeConstantForSpeed(
        80.0f, tunex::CorrectionMode::Musical);
    check(slow > fast, "higher Speed produces a shorter response time");

    const float musical = tunex::PitchCorrectionEngine::timeConstantForSpeed(
        50.0f, tunex::CorrectionMode::Musical);
    const float melodic = tunex::PitchCorrectionEngine::timeConstantForSpeed(
        50.0f, tunex::CorrectionMode::Melodic);
    const float hardTune = tunex::PitchCorrectionEngine::timeConstantForSpeed(
        50.0f, tunex::CorrectionMode::HardTune);
    check(musical > melodic && melodic > hardTune,
          "modes have progressively faster response curves");

    check(!engine.process(0.0f, 0, tunex::ScaleType::Major,
                          100.0f, 50.0f, tunex::CorrectionMode::Musical,
                          11.6f).valid,
          "invalid pitch estimates do not produce corrections");

    check(tunex::PitchCorrectionEngine::timeConstantForSpeed(
              -20.0f, tunex::CorrectionMode::Musical) ==
          tunex::PitchCorrectionEngine::timeConstantForSpeed(
              0.0f, tunex::CorrectionMode::Musical),
          "Speed is clamped at its lower bound");
    check(tunex::PitchCorrectionEngine::timeConstantForSpeed(
              120.0f, tunex::CorrectionMode::Musical) ==
          tunex::PitchCorrectionEngine::timeConstantForSpeed(
              100.0f, tunex::CorrectionMode::Musical),
          "Speed is clamped at its upper bound");

    std::printf("\n%d failure(s)\n", failures);
    return failures == 0 ? 0 : 1;
}
