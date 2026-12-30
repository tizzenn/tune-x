#pragma once

namespace tunex
{

// Stabilizes successive F0 estimates without quantizing them to musical notes.
// Large jumps require repeated agreement so a one-frame octave error is rejected.
// All state is fixed-size; process() performs no allocation.
class NoteTracker
{
public:
    struct Result
    {
        float frequencyHz = 0.0f;
        float confidence = 0.0f;
        bool voiced = false;
        bool changed = false;
    };

    Result process(float frequencyHz,
                   float confidence,
                   bool voiced,
                   float frameDurationMs,
                   float trackingPercent = 50.0f);

    void reset();

private:
    float currentHz_ = 0.0f;
    float confidence_ = 0.0f;
    float candidateHz_ = 0.0f;
    int candidateFrames_ = 0;
    float candidateElapsedMs_ = 0.0f;
    float unvoicedMs_ = 0.0f;
};

} // namespace tunex
