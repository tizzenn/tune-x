#include "../src/dsp/AnalysisScheduler.h"

#include <cstdio>
#include <vector>

int main()
{
    int failures = 0;
    auto check = [&failures](bool ok, const char* label)
    {
        std::printf("%s %s\n", ok ? "PASS" : "FAIL", label);
        if (!ok) ++failures;
    };

    tunex::AnalysisScheduler scheduler(8, 4);
    float window[8] = {};

    int triggers = 0;
    for (int i = 0; i < 7; ++i)
        if (scheduler.push(static_cast<float>(i)))
            ++triggers;
    check(triggers == 0 && !scheduler.ready(),
          "does not report an incomplete analysis window");

    check(scheduler.push(7.0f) && scheduler.ready(),
          "reports the first complete window");
    check(scheduler.copyWindow(window, 8),
          "copies a complete window");
    bool ordered = true;
    for (int i = 0; i < 8; ++i)
        ordered = ordered && window[i] == static_cast<float>(i);
    check(ordered, "first window is chronological");

    for (int i = 8; i < 11; ++i)
        check(!scheduler.push(static_cast<float>(i)),
              "waits for the configured hop");
    check(scheduler.push(11.0f), "reports the next window at the hop boundary");

    check(scheduler.copyWindow(window, 8),
          "copies the wrapped ring window");
    ordered = true;
    for (int i = 0; i < 8; ++i)
        ordered = ordered && window[i] == static_cast<float>(i + 4);
    check(ordered, "wrapped window remains chronological");

    check(!scheduler.copyWindow(window, 7),
          "rejects a destination smaller than the window");

    scheduler.reset();
    check(!scheduler.ready() && !scheduler.copyWindow(window, 8),
          "reset clears the scheduler state");

    std::printf("\n%d failure(s)\n", failures);
    return failures == 0 ? 0 : 1;
}
