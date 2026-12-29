#pragma once

namespace tunex
{

// Frame-rate one-pole smoother for pitch-correction offsets, expressed in cents.
// It is intentionally independent from the pitch shifter and performs no allocation.
class CorrectionSmoother
{
public:
    float process(float targetCents, float frameDurationMs, float timeMs);
    void reset(float initialCents = 0.0f);
    float currentCents() const { return currentCents_; }

private:
    float currentCents_ = 0.0f;
    bool initialized_ = false;
};

} // namespace tunex
