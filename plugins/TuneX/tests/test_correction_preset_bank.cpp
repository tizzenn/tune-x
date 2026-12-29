#include "../src/dsp/CorrectionPresetBank.h"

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

    for (int mode = 0; mode < 3; ++mode)
    {
        for (int preset = 0; preset < 5; ++preset)
        {
            tunex::CorrectionPresetBank::Values values;
            const bool valid = tunex::CorrectionPresetBank::get(
                static_cast<tunex::CorrectionMode>(mode),
                static_cast<tunex::CorrectionPreset>(preset), values);
            check(valid && values.strengthPercent >= 0.0f &&
                      values.strengthPercent <= 100.0f &&
                      values.speedPercent >= 0.0f &&
                      values.speedPercent <= 100.0f &&
                      values.humanizePercent >= 0.0f &&
                      values.humanizePercent <= 100.0f &&
                      values.formantPercent == 50.0f &&
                      values.mixPercent == 100.0f && values.outputDb == 0.0f,
                  "factory preset values remain inside the parameter contract");
        }
    }

    tunex::PitchCorrectionController::Settings settings;
    settings.mode = tunex::CorrectionMode::Melodic;
    settings.keyRoot = 7;
    settings.scale = tunex::ScaleType::HarmonicMinor;
    settings.referenceHz = 442.0f;
    settings.fineTuneCents = -12.0f;
    check(tunex::CorrectionPresetBank::apply(
              tunex::CorrectionMode::Musical,
              tunex::CorrectionPreset::Extreme, settings) &&
              settings.mode == tunex::CorrectionMode::Melodic &&
              settings.keyRoot == 7 &&
              settings.scale == tunex::ScaleType::HarmonicMinor &&
              settings.referenceHz == 442.0f &&
              settings.fineTuneCents == -12.0f &&
              settings.strengthPercent == 100.0f &&
              settings.speedPercent == 85.0f &&
              settings.humanizePercent == 15.0f,
          "preset changes correction values without changing mode or key/scale");

    tunex::CorrectionPresetBank::Values invalid;
    check(!tunex::CorrectionPresetBank::get(
              static_cast<tunex::CorrectionMode>(99),
              tunex::CorrectionPreset::Natural, invalid),
          "rejects invalid mode values");
    check(!tunex::CorrectionPresetBank::get(
              tunex::CorrectionMode::Musical,
              static_cast<tunex::CorrectionPreset>(99), invalid),
          "rejects invalid preset values");

    std::printf("\n%d failure(s)\n", failures);
    return failures == 0 ? 0 : 1;
}
