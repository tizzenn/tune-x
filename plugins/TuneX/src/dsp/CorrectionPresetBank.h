#pragma once

#include "PitchCorrectionController.h"

namespace tunex
{

enum class CorrectionPreset
{
    Natural = 0,
    Tight,
    Strong,
    Extreme,
    Robot
};

// Factory snapshots are provisional starting points. Applying a preset changes
// correction intensity/speed/Humanize only; mode, key, scale and tuning remain
// under the user's independent control.
class CorrectionPresetBank
{
public:
    struct Values
    {
        float strengthPercent = 85.0f;
        float speedPercent = 20.0f;
        float humanizePercent = 15.0f;
        float formantPercent = 50.0f;
        float mixPercent = 100.0f;
        float outputDb = 0.0f;
    };

    static bool get(CorrectionMode mode,
                    CorrectionPreset preset,
                    Values& values);

    static bool apply(CorrectionMode mode,
                      CorrectionPreset preset,
                      PitchCorrectionController::Settings& settings);
};

} // namespace tunex
