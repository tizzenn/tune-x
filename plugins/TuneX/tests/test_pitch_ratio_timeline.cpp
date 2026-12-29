#include "../src/dsp/PitchRatioTimeline.h"

#include <cmath>
#include <cstdio>

int main()
{
    int failures = 0;
    const auto check = [&failures](bool ok, const char* label)
    {
        std::printf("%s %s\n", ok ? "PASS" : "FAIL", label);
        if (!ok) ++failures;
    };

    std::uint64_t samples[3]{};
    float ratios[3]{};
    float wet[3]{};
    tunex::PitchRatioTimeline timeline;
    check(timeline.configure(samples, ratios, wet, 3),
          "configures fixed-capacity synchronized control history");
    check(timeline.push(100, 1.0f, 0.0f) &&
              timeline.push(200, 2.0f, 1.0f),
          "accepts strictly increasing control timestamps");

    tunex::PitchRatioTimeline::Control control;
    check(timeline.query(100, control) && control.pitchRatio == 1.0f &&
              control.regionWet == 0.0f,
          "returns exact control at lower timestamp");
    check(timeline.query(150, control) &&
              std::fabs(control.pitchRatio - std::sqrt(2.0f)) < 1.0e-4f &&
              std::fabs(control.regionWet - 0.5f) < 1.0e-5f,
          "interpolates ratio logarithmically and wet amount linearly");
    check(timeline.query(200, control) && control.pitchRatio == 2.0f,
          "returns exact control at upper timestamp");
    check(!timeline.query(99, control) && !timeline.query(201, control),
          "rejects extrapolation outside known control timestamps");
    check(!timeline.push(200, 1.0f, 0.5f),
          "rejects duplicate or out-of-order control timestamps");

    check(timeline.push(300, 0.5f, 0.25f) &&
              timeline.push(400, 1.5f, 0.75f),
          "overwrites oldest points when fixed history is full");
    check(!timeline.query(100, control) && timeline.query(350, control),
          "ring history retains only the newest interpolation range");
    check(timeline.query(350, control) &&
              std::fabs(control.pitchRatio - std::sqrt(0.75f)) < 1.0e-4f,
          "logarithmic interpolation remains correct after ring wrap");

    check(!timeline.push(500, 0.0f, 0.5f),
          "rejects zero pitch ratio");
    check(!timeline.push(500, 1.0f, 1.5f),
          "rejects wet amounts outside unit interval");

    timeline.reset();
    check(timeline.empty() && !timeline.query(350, control),
          "reset clears the control timeline");

    std::printf("\n%d failure(s)\n", failures);
    return failures == 0 ? 0 : 1;
}
