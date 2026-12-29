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

    const std::uint64_t querySamples[] = {200, 250, 350, 400};
    tunex::PitchRatioTimeline::Control controls[4]{};
    check(timeline.queryMany(querySamples, 4, controls, 4) &&
              controls[0].pitchRatio == 2.0f &&
              std::fabs(controls[1].pitchRatio - 1.0f) < 1.0e-5f &&
              std::fabs(controls[2].pitchRatio - std::sqrt(0.75f)) < 1.0e-4f,
          "batch query interpolates sorted source-mark timestamps");
    const std::uint64_t unorderedQueries[] = {300, 250};
    controls[0].pitchRatio = 42.0f;
    check(!timeline.queryMany(unorderedQueries, 2, controls, 4) &&
              controls[0].pitchRatio == 42.0f,
          "batch query rejects unordered timestamps");

    float wetEnvelope[201]{};
    check(timeline.queryWetEnvelope(200, 201, wetEnvelope, 201) &&
              wetEnvelope[0] == 1.0f &&
              std::fabs(wetEnvelope[100] - 0.25f) < 1.0e-5f &&
              std::fabs(wetEnvelope[200] - 0.75f) < 1.0e-5f,
          "queries a per-sample wet envelope across a complete host block");
    wetEnvelope[0] = 42.0f;
    check(!timeline.queryWetEnvelope(199, 3, wetEnvelope, 201) &&
              !timeline.queryWetEnvelope(399, 3, wetEnvelope, 201) &&
              wetEnvelope[0] == 42.0f,
          "wet envelope rejects blocks outside retained control history");

    check(!timeline.push(500, 0.0f, 0.5f),    check(!timeline.push(500, 0.0f, 0.5f),
          "rejects zero pitch ratio");
    check(!timeline.push(500, 1.0f, 1.5f),
          "rejects wet amounts outside unit interval");

    timeline.reset();
    check(timeline.empty() && !timeline.query(350, control),
          "reset clears the control timeline");

    std::printf("\n%d failure(s)\n", failures);
    return failures == 0 ? 0 : 1;
}
