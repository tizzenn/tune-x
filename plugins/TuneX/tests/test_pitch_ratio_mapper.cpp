#include "../src/dsp/PitchRatioMapper.h"

#include <cmath>
#include <cstdio>
#include <limits>

int main()
{
    int failures = 0;
    const auto check = [&failures](bool ok, const char* name)
    {
        std::printf("%s %s\n", ok ? "PASS" : "FAIL", name);
        if (!ok) ++failures;
    };

    tunex::PitchRatioMapper mapper;
    auto result = mapper.fromCorrectionCents(0.0f);
    check(result.valid && !result.clamped && result.ratio == 1.0f,
          "zero cents maps to unity ratio");

    result = mapper.fromCorrectionCents(1200.0f);
    check(result.valid && std::fabs(result.ratio - 2.0f) < 1.0e-5f,
          "positive octave maps to double playback ratio");

    result = mapper.fromCorrectionCents(-1200.0f);
    check(result.valid && std::fabs(result.ratio - 0.5f) < 1.0e-5f,
          "negative octave maps to half playback ratio");

    result = mapper.fromCorrectionCents(700.0f);
    check(result.valid && result.ratio > 1.0f,
          "positive correction raises the pitch ratio");

    result = mapper.fromCorrectionCents(-700.0f);
    check(result.valid && result.ratio < 1.0f,
          "negative correction lowers the pitch ratio");

    result = mapper.fromCorrectionCents(5000.0f);
    check(result.valid && result.clamped &&
              result.ratio == tunex::PitchRatioMapper::MaxRatio,
          "extreme positive correction is bounded");

    result = mapper.fromCorrectionCents(-5000.0f);
    check(result.valid && result.clamped &&
              result.ratio == tunex::PitchRatioMapper::MinRatio,
          "extreme negative correction is bounded");

    result = mapper.fromCorrectionCents(
        std::numeric_limits<float>::quiet_NaN());
    check(!result.valid, "rejects NaN correction");

    result = mapper.fromCorrectionCents(
        std::numeric_limits<float>::infinity());
    check(!result.valid, "rejects infinite correction");

    std::printf("\n%d failure(s)\n", failures);
    return failures == 0 ? 0 : 1;
}
