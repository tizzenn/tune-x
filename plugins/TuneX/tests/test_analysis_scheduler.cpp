#include "../src/dsp/AnalysisScheduler.h"

#include <cstdio>

int main()
{
    constexpr int kWindow = 32;
    constexpr int kHop = 8;
    int failures = 0;
    auto check = [&failures](bool ok, const char* label)
    {
        std::printf("%s %s\n", ok ? "PASS" : "FAIL", label);
        if (!ok) ++failures;
    };

    tunex::AnalysisScheduler scheduler(kWindow, kHop);
    float window[kWindow] = {};

    for (int i = 0; i < kWindow - 1; ++i)
        check(!scheduler.push(static_cast<float>(i)),
              "does not report an incomplete analysis window");

    tunex::AnalysisScheduler::WindowTiming timing;
    check(scheduler.push(static_cast<float>(kWindow - 1), &timing) && scheduler.ready(),
          "reports the first complete window");
    check(timing.valid && timing.startSample == 0 && timing.centerSample == 15 &&
          timing.endSample == 31 && timing.sequence == 0,
          "first window reports exact start, center, end and sequence");
    check(scheduler.copyWindow(window, kWindow),
          "copies a complete window");
    bool ordered = true;
    for (int i = 0; i < kWindow; ++i)
        ordered = ordered && window[i] == static_cast<float>(i);
    check(ordered, "first window is chronological");

    for (int i = 0; i < kHop - 1; ++i)
        check(!scheduler.push(static_cast<float>(kWindow + i)),
              "waits for the configured hop");
    check(scheduler.push(static_cast<float>(kWindow + kHop - 1), &timing),
          "reports the next window at the hop boundary");
    check(timing.valid && timing.startSample == 8 && timing.centerSample == 23 &&
          timing.endSample == 39 && timing.sequence == 1,
          "overlapping window timing advances by exactly one hop");

    check(scheduler.copyWindow(window, kWindow),
          "copies the wrapped ring window");
    ordered = true;
    for (int i = 0; i < kWindow; ++i)
        ordered = ordered && window[i] == static_cast<float>(i + kHop);
    check(ordered, "wrapped window remains chronological");

    check(!scheduler.copyWindow(window, kWindow - 1),
          "rejects a destination smaller than the window");

    scheduler.reset();
    check(!scheduler.ready() && !scheduler.copyWindow(window, kWindow),
          "reset clears the scheduler state");
    check(scheduler.push(0.0f, &timing) == false && !timing.valid,
          "reset also clears absolute sample timing");

    std::printf("\n%d failure(s)\n", failures);
    return failures == 0 ? 0 : 1;
}
