#include "../src/dsp/NoteTracker.h"

#include <cmath>
#include <cstdio>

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
    auto confirmed = tracker.process(440.0f, 0.98f, true, 5.0f);
    check(confirmed.voiced && near(confirmed.frequencyHz, 440.0f, 2.0f),
          "persistent octave transition accepted");

    tracker.reset();
    tracker.process(220.0f, 0.98f, true, 5.0f, 0.0f);
    tracker.process(440.0f, 0.98f, true, 5.0f, 0.0f);
    auto fastTransition = tracker.process(440.0f, 0.98f, true, 5.0f, 0.0f);
    check(fastTransition.changed && near(fastTransition.frequencyHz, 440.0f, 2.0f),
          "low tracking accepts a confirmed transition quickly");

    tracker.reset();
    tracker.process(220.0f, 0.98f, true, 5.0f, 100.0f);
    tracker.process(440.0f, 0.98f, true, 5.0f, 100.0f);
    tracker.process(440.0f, 0.98f, true, 5.0f, 100.0f);
    tracker.process(440.0f, 0.98f, true, 5.0f, 100.0f);
    auto slowTransition = tracker.process(440.0f, 0.98f, true, 5.0f, 100.0f);
    check(slowTransition.changed && near(slowTransition.frequencyHz, 440.0f, 2.0f),
          "high tracking requires more agreement for large note changes");

    auto gap = tracker.process(0.0f, 0.0f, false, 20.0f);
    check(gap.voiced, "short unvoiced gap bridged");

    auto silence = tracker.process(0.0f, 0.0f, false, 40.0f);
    check(!silence.voiced && silence.frequencyHz == 0.0f,
          "long unvoiced gap releases pitch");

    std::printf("\n%d failure(s)\n", failures);
    return failures == 0 ? 0 : 1;
}
