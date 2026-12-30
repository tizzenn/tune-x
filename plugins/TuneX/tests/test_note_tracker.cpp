#include "../src/dsp/NoteTracker.h"

#include <cmath>
#include <cstdio>
#include <limits>

namespace
{
bool near(float actual, float expected, float cents)
{
    if (actual <= 0.0f) return false;
    return std::fabs(1200.0f * std::log2(actual / expected)) <= cents;
}
}

int main()
{
    tunex::NoteTracker tracker;
    int failures = 0;

    auto check = [&failures](bool ok, const char* label)
    {
        std::printf("%s %s\n", ok ? "PASS" : "FAIL", label);
        if (!ok) ++failures;
    };

    auto first = tracker.process(220.0f, 0.98f, true, 5.0f);
    check(first.voiced && near(first.frequencyHz, 220.0f, 1.0f),
          "initial voiced pitch accepted");

    auto glitch = tracker.process(440.0f, 0.99f, true, 5.0f);
    check(glitch.voiced && near(glitch.frequencyHz, 220.0f, 1.0f),
          "single octave jump rejected");

    auto returnToPitch = tracker.process(220.0f, 0.98f, true, 5.0f);
    check(returnToPitch.voiced && near(returnToPitch.frequencyHz, 220.0f, 5.0f),
          "stable pitch resumes after glitch");

    tracker.process(440.0f, 0.98f, true, 5.0f);
    tracker.process(440.0f, 0.98f, true, 5.0f);
    tracker.process(440.0f, 0.98f, true, 5.0f);
    tracker.process(440.0f, 0.98f, true, 5.0f);
    auto confirmed = tracker.process(440.0f, 0.98f, true, 5.0f);
    check(confirmed.voiced && near(confirmed.frequencyHz, 440.0f, 2.0f),
          "persistent octave transition accepted");

    tracker.reset();
    tracker.process(220.0f, 0.98f, true, 5.0f, 0.0f);
    tracker.process(440.0f, 0.98f, true, 5.0f, 0.0f);
    tracker.process(440.0f, 0.98f, true, 5.0f, 0.0f);
    auto fastTransition = tracker.process(440.0f, 0.98f, true, 5.0f, 0.0f);
    check(fastTransition.changed && near(fastTransition.frequencyHz, 440.0f, 2.0f),
          "low tracking accepts a confirmed transition quickly");

    tracker.reset();
    tracker.process(220.0f, 0.98f, true, 5.0f, 100.0f);
    tracker.process(440.0f, 0.98f, true, 5.0f, 100.0f);
    tracker.process(440.0f, 0.98f, true, 5.0f, 100.0f);
    tracker.process(440.0f, 0.98f, true, 5.0f, 100.0f);
    tracker.process(440.0f, 0.98f, true, 5.0f, 100.0f);
    tracker.process(440.0f, 0.98f, true, 5.0f, 100.0f);
    tracker.process(440.0f, 0.98f, true, 5.0f, 100.0f);
    auto slowTransition = tracker.process(440.0f, 0.98f, true, 5.0f, 100.0f);
    check(slowTransition.changed && near(slowTransition.frequencyHz, 440.0f, 2.0f),
          "high tracking requires more agreement for large note changes");

    tunex::NoteTracker fiveMsTransition;
    tunex::NoteTracker tenMsTransition;
    fiveMsTransition.process(220.0f, 0.98f, true, 5.0f, 50.0f);
    tenMsTransition.process(220.0f, 0.98f, true, 10.0f, 50.0f);
    float fiveMsAcceptedAt = 0.0f;
    float tenMsAcceptedAt = 0.0f;
    for (int i = 1; i <= 10; ++i)
    {
        const auto result = fiveMsTransition.process(
            440.0f, 0.98f, true, 5.0f, 50.0f);
        if (result.changed && fiveMsAcceptedAt == 0.0f)
            fiveMsAcceptedAt = static_cast<float>(i) * 5.0f;
    }
    for (int i = 1; i <= 10; ++i)
    {
        const auto result = tenMsTransition.process(
            440.0f, 0.98f, true, 10.0f, 50.0f);
        if (result.changed && tenMsAcceptedAt == 0.0f)
            tenMsAcceptedAt = static_cast<float>(i) * 10.0f;
    }
    check(fiveMsAcceptedAt > 0.0f && tenMsAcceptedAt > 0.0f &&
              std::fabs(fiveMsAcceptedAt - tenMsAcceptedAt) <= 5.0f,
          "large note transition confirmation is time-based across frame sizes");

    tunex::NoteTracker glideLoose;
    tunex::NoteTracker glideStable;
    glideLoose.process(220.0f, 0.98f, true, 5.0f, 0.0f);
    glideStable.process(220.0f, 0.98f, true, 5.0f, 100.0f);
    float previousGlideLoose = 220.0f;
    float previousGlideStable = 220.0f;
    float glideLooseFinal = 220.0f;
    float glideStableFinal = 220.0f;
    bool glideMonotonic = true;
    for (int i = 1; i <= 20; ++i)
    {
        const float cents = 193.0f * static_cast<float>(i) / 20.0f;
        const float inputHz = 220.0f * std::exp2(cents / 1200.0f);
        const auto loose = glideLoose.process(inputHz, 0.98f, true, 5.0f, 0.0f);
        const auto stable = glideStable.process(inputHz, 0.98f, true, 5.0f, 100.0f);
        glideMonotonic = glideMonotonic &&
            loose.frequencyHz >= previousGlideLoose &&
            stable.frequencyHz >= previousGlideStable;
        previousGlideLoose = loose.frequencyHz;
        previousGlideStable = stable.frequencyHz;
        glideLooseFinal = loose.frequencyHz;
        glideStableFinal = stable.frequencyHz;
    }
    check(glideMonotonic && near(glideLooseFinal, 220.0f * std::exp2(193.0f / 1200.0f), 20.0f) &&
              near(glideStableFinal, 220.0f * std::exp2(193.0f / 1200.0f), 60.0f),
          "Tracking smooths deliberate pitch glides without mistaking them for octave jumps");

    tunex::NoteTracker looseTracker;
    tunex::NoteTracker stableTracker;
    looseTracker.process(220.0f, 0.98f, true, 5.0f, 0.0f);
    stableTracker.process(220.0f, 0.98f, true, 5.0f, 100.0f);
    double looseDeviation = 0.0;
    double stableDeviation = 0.0;
    for (int i = 0; i < 40; ++i)
    {
        const float vibratoCents = 20.0f *
            std::sin(2.0f * 3.14159265358979323846f * 5.0f * i * 0.005f);
        const float inputHz = 220.0f * std::exp2(vibratoCents / 1200.0f);
        const auto loose = looseTracker.process(inputHz, 0.98f, true, 5.0f, 0.0f);
        const auto stable = stableTracker.process(inputHz, 0.98f, true, 5.0f, 100.0f);
        const float looseCents = 1200.0f * std::log2(loose.frequencyHz / 220.0f);
        const float stableCents = 1200.0f * std::log2(stable.frequencyHz / 220.0f);
        looseDeviation += static_cast<double>(looseCents) * looseCents;
        stableDeviation += static_cast<double>(stableCents) * stableCents;
    }
    check(stableDeviation < looseDeviation,
          "high tracking smooths more rapid vibrato than low tracking");

    tracker.reset();
    const auto confidenceStart = tracker.process(220.0f, 0.50f, true, 5.0f);
    const auto confidenceRise = tracker.process(220.0f, 1.00f, true, 5.0f);
    check(confidenceStart.confidence > 0.0f &&
              confidenceStart.confidence <= 0.50f &&
              confidenceRise.confidence > confidenceStart.confidence &&
              confidenceRise.confidence < 1.0f,
          "confidence follows a time-smoothed response instead of jumping per frame");

    tunex::NoteTracker transitionConfidenceTracker;
    transitionConfidenceTracker.process(220.0f, 0.50f, true, 5.0f);
    transitionConfidenceTracker.process(440.0f, 1.00f, true, 5.0f);
    transitionConfidenceTracker.process(440.0f, 1.00f, true, 5.0f);
    transitionConfidenceTracker.process(440.0f, 1.00f, true, 5.0f);
    transitionConfidenceTracker.process(440.0f, 1.00f, true, 5.0f);
    const auto transitionConfidence = transitionConfidenceTracker.process(
        440.0f, 1.00f, true, 5.0f);
    check(transitionConfidence.changed &&
              transitionConfidence.confidence > 0.50f &&
              transitionConfidence.confidence < 1.0f,
          "confirmed note transitions retain elapsed-time confidence smoothing");

    tunex::NoteTracker fiveMsTracker;
    tunex::NoteTracker tenMsTracker;
    fiveMsTracker.process(220.0f, 0.20f, true, 5.0f);
    tenMsTracker.process(220.0f, 0.20f, true, 10.0f);
    tunex::NoteTracker::Result fiveMsResult;
    tunex::NoteTracker::Result tenMsResult;
    for (int i = 0; i < 4; ++i)
        fiveMsResult = fiveMsTracker.process(220.0f, 1.0f, true, 5.0f);
    for (int i = 0; i < 2; ++i)
        tenMsResult = tenMsTracker.process(220.0f, 1.0f, true, 10.0f);
    check(std::fabs(fiveMsResult.confidence - tenMsResult.confidence) < 1.0e-5f,
          "confidence smoothing is invariant to host analysis frame duration");

    tracker.reset();
    const auto invalidConfidence = tracker.process(
        220.0f, std::numeric_limits<float>::quiet_NaN(), true, 5.0f);
    check(!invalidConfidence.voiced,
          "non-finite detector confidence is rejected safely");

    tracker.reset();
    tracker.process(220.0f, 0.98f, true, 5.0f);
    auto gap = tracker.process(0.0f, 0.0f, false, 20.0f);
    check(gap.voiced, "short unvoiced gap bridged");

    auto silence = tracker.process(0.0f, 0.0f, false, 40.0f);
    check(!silence.voiced && silence.frequencyHz == 0.0f,
          "long unvoiced gap releases pitch");

    std::printf("\n%d failure(s)\n", failures);
    return failures == 0 ? 0 : 1;
}
