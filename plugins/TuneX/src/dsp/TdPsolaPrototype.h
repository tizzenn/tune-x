#pragma once

namespace tunex
{

// Experimental, offline TD-PSOLA-style renderer driven by supplied pitch marks.
// It is deliberately not connected to the MPC audio callback.
class TdPsolaPrototype
{
public:
    static constexpr int MaxFrames = 8192;

    struct Result
    {
        bool valid = false;
        int renderedGrains = 0;
    };

    // pitchRatio > 1 raises pitch; pitchRatio < 1 lowers pitch.
    // sourceMarks must be strictly increasing sample positions for voiced epochs.
    // Input and output must not alias. Invalid input is copied dry when possible.
    Result render(const float* input,
                  int frameCount,
                  const int* sourceMarks,
                  int markCount,
                  float pitchRatio,
                  float* output);

private:
    float normalization_[MaxFrames]{};
};

} // namespace tunex
