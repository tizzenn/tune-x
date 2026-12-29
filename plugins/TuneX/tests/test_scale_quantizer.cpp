#include "../src/dsp/ScaleQuantizer.h"

#include <cmath>
#include <cstdio>

namespace
{
bool near(float a, float b, float tolerance = 0.15f)
{
    return std::fabs(a - b) <= tolerance;
}
}

int main()
{
    int failures = 0;
    auto check = [&failures](bool ok, const char* label)
    {
        std::printf("%s %s\n", ok ? "PASS" : "FAIL", label);
        if (!ok) ++failures;
    };

    tunex::ScaleQuantizer quantizer;

    const auto inTune = quantizer.quantize(329.6276f, 0, tunex::ScaleType::Major);
    check(inTune.valid && near(inTune.targetFrequencyHz, 329.6276f),
          "in-scale E4 remains unchanged in C major");

    const auto sharp = quantizer.quantize(380.0f, 0, tunex::ScaleType::Major);
    check(sharp.valid && near(sharp.targetFrequencyHz, 391.9954f),
          "a pitch between F and G moves to the nearer G in C major");

    check(sharp.valid && sharp.centsToTarget > 0.0f,
          "positive correction raises a flat input toward its target");

    const auto transposed = quantizer.quantize(369.9944f, 7, tunex::ScaleType::Major);
    check(transposed.valid && near(transposed.targetFrequencyHz, 369.9944f),
          "key transposition changes the permitted notes");

    const auto chromatic = quantizer.quantize(369.9944f, 0, tunex::ScaleType::Chromatic);
    check(chromatic.valid && near(chromatic.targetFrequencyHz, 369.9944f),
          "chromatic scale preserves every semitone");

    const auto harmonic = quantizer.quantize(493.8833f, 0, tunex::ScaleType::HarmonicMinor);
    check(harmonic.valid && near(harmonic.targetFrequencyHz, 493.8833f),
          "harmonic minor includes its raised seventh");

    const auto custom = quantizer.quantize(440.0f, 0, tunex::ScaleType::Custom,
                                           440.0f, 0.0f, static_cast<unsigned short>(1u << 9));
    check(custom.valid && near(custom.targetFrequencyHz, 440.0f),
          "custom mask accepts the selected pitch class");

    const auto fine = quantizer.quantize(442.5489f, 0, tunex::ScaleType::Chromatic,
                                         440.0f, 10.0f);
    check(fine.valid && near(fine.targetFrequencyHz, 442.5489f),
          "fine tune shifts the reference tuning");

    check(!quantizer.quantize(0.0f, 0, tunex::ScaleType::Major).valid,
          "rejects zero frequency");
    check(!quantizer.quantize(440.0f, 12, tunex::ScaleType::Major).valid,
          "rejects invalid key");
    check(!quantizer.quantize(440.0f, 0, tunex::ScaleType::Custom,
                              440.0f, 0.0f, 0).valid,
          "rejects an empty custom scale");

    std::printf("\n%d failure(s)\n", failures);
    return failures == 0 ? 0 : 1;
}
