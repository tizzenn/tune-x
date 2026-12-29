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

    check(scheduler.push(static_cast<float>(kWindow - 1)) && scheduler.ready(),
          "reports the first complete window");
    check(scheduler.copyWindow(window, kWindow),
          "copies a complete window");
    bool ordered = true;
    for (int i = 0; i < kWindow; ++i)
        ordered = ordered && window[i] == static_cast<float>(i);
    check(ordered, "first window is chronological");

    for (int i = 0; i < kHop - 1; ++i)
        check(!scheduler.push(static_cast<float>(kWindow + i)),
              "waits for the configured hop");
    check(scheduler.push(static_cast<float>(kWindow + kHop - 1)),
          "reports the next window at the hop boundary");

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

    std::printf("\n%d failure(s)\n", failures);
    return failures == 0 ? 0 : 1;
}
