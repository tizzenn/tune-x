#include "dsp/CorrectionPresetBank.h"

namespace tunex
{
namespace
{
constexpr CorrectionPresetBank::Values kPresets[3][5] =
{
    { // Musical
        {55.0f, 25.0f, 75.0f, 50.0f, 100.0f, 0.0f},
        {70.0f, 45.0f, 55.0f, 50.0f, 100.0f, 0.0f},
        {85.0f, 65.0f, 35.0f, 50.0f, 100.0f, 0.0f},
        {100.0f, 85.0f, 15.0f, 50.0f, 100.0f, 0.0f},
        {100.0f, 100.0f, 0.0f, 50.0f, 100.0f, 0.0f}
    },
    { // Melodic
        {65.0f, 50.0f, 55.0f, 50.0f, 100.0f, 0.0f},
        {80.0f, 70.0f, 35.0f, 50.0f, 100.0f, 0.0f},
        {90.0f, 85.0f, 20.0f, 50.0f, 100.0f, 0.0f},
        {100.0f, 95.0f, 5.0f, 50.0f, 100.0f, 0.0f},
        {100.0f, 100.0f, 0.0f, 50.0f, 100.0f, 0.0f}
    },
    { // Hard Tune
        {75.0f, 80.0f, 20.0f, 50.0f, 100.0f, 0.0f},
        {90.0f, 90.0f, 10.0f, 50.0f, 100.0f, 0.0f},
        {100.0f, 95.0f, 5.0f, 50.0f, 100.0f, 0.0f},
        {100.0f, 100.0f, 0.0f, 50.0f, 100.0f, 0.0f},
        {100.0f, 100.0f, 0.0f, 50.0f, 100.0f, 0.0f}
    }
};
}

bool CorrectionPresetBank::get(CorrectionMode mode,
                               CorrectionPreset preset,
                               Values& values)
{
    const int modeIndex = static_cast<int>(mode);
    const int presetIndex = static_cast<int>(preset);
    if (modeIndex < 0 || modeIndex >= 3 ||
        presetIndex < 0 || presetIndex >= 5)
        return false;

    values = kPresets[modeIndex][presetIndex];
    return true;
}

bool CorrectionPresetBank::apply(
    CorrectionMode mode,
    CorrectionPreset preset,
    PitchCorrectionController::Settings& settings)
{
    Values values;
    if (!get(mode, preset, values))
        return false;

    settings.strengthPercent = values.strengthPercent;
    settings.speedPercent = values.speedPercent;
    settings.humanizePercent = values.humanizePercent;
    // Intentionally do not change settings.mode, key, scale, reference or
    // fine tune: preset selection never silently changes musical context.
    return true;
}

} // namespace tunex
