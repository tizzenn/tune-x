#include "NoteTracker.h"

#include <algorithm>
#include <cmath>

namespace tunex
{

void NoteTracker::reset()
{
    currentHz_ = 0.0f;
    confidence_ = 0.0f;
    candidateHz_ = 0.0f;
    candidateFrames_ = 0;
    candidateElapsedMs_ = 0.0f;
    unvoicedMs_ = 0.0f;
}

NoteTracker::Result NoteTracker::process(float frequencyHz,
                                         float confidence,
                                         bool voiced,
                                         float frameDurationMs,
                                         float trackingPercent)
{
    Result result;

    frameDurationMs = std::isfinite(frameDurationMs)
        ? std::max(0.0f, std::min(frameDurationMs, 100.0f)) : 0.0f;
    confidence = std::isfinite(confidence)
        ? std::max(0.0f, std::min(confidence, 1.0f)) : 0.0f;
    trackingPercent = std::isfinite(trackingPercent)
        ? std::max(0.0f, std::min(trackingPercent, 100.0f)) : 50.0f;

    const bool valid = voiced &&
                       std::isfinite(frequencyHz) &&
                       frequencyHz > 0.0f &&
                       confidence >= 0.45f;

    if (!valid)
    {
        unvoicedMs_ += frameDurationMs;
        candidateFrames_ = 0;
        candidateElapsedMs_ = 0.0f;
        candidateHz_ = 0.0f;

        // Bridge short unvoiced gaps such as consonants, but release after
        // a bounded interval so silence cannot leave a stale note indefinitely.
        if (currentHz_ > 0.0f && unvoicedMs_ <= 35.0f)
        {
            result.frequencyHz = currentHz_;
            result.confidence = confidence_ * std::max(0.0f, 1.0f - unvoicedMs_ / 45.0f);
            result.voiced = true;
        }
        else
        {
            if (currentHz_ > 0.0f)
                result.changed = true;
            reset();
        }
        return result;
    }

    unvoicedMs_ = 0.0f;

    if (currentHz_ <= 0.0f)
    {
        currentHz_ = frequencyHz;
        confidence_ = confidence;
        result.frequencyHz = currentHz_;
        result.confidence = confidence_;
        result.voiced = true;
        result.changed = true;
        return result;
    }

    const float centsFromCurrent = 1200.0f * std::log2(frequencyHz / currentHz_);

    // Vibrato and small pitch motion are smoothed in log-frequency space.
    // Jumps larger than 120 cents are treated as a possible note transition
    // or octave error and require at least two agreeing frames plus 10–30 ms of elapsed confirmation time, depending on Tracking.
    if (std::fabs(centsFromCurrent) <= 120.0f)
    {
        const float trackingTimeMs = 6.0f +
            0.18f * trackingPercent;
        const float alpha = 1.0f -
            std::exp(-frameDurationMs / trackingTimeMs);
        const float currentLog = std::log(currentHz_);
        const float targetLog = std::log(frequencyHz);
        currentHz_ = std::exp(currentLog + alpha * (targetLog - currentLog));
        candidateFrames_ = 0;
        candidateElapsedMs_ = 0.0f;
        candidateHz_ = 0.0f;
    }
    else
    {
        bool agreesWithCandidate = false;
        if (candidateHz_ > 0.0f)
        {
            const float candidateCents = 1200.0f * std::log2(frequencyHz / candidateHz_);
            agreesWithCandidate = std::fabs(candidateCents) <= 60.0f;
        }

        if (agreesWithCandidate)
        {
            ++candidateFrames_;
            candidateElapsedMs_ += frameDurationMs;
            const float alpha = 0.5f;
            candidateHz_ = std::exp(std::log(candidateHz_) * (1.0f - alpha) +
                                    std::log(frequencyHz) * alpha);
        }
        else
        {
            candidateHz_ = frequencyHz;
            candidateFrames_ = 1;
            candidateElapsedMs_ = 0.0f;
        }

        const float requiredTransitionMs =
            10.0f + 0.20f * trackingPercent;
        if (candidateFrames_ >= 2 &&
            candidateElapsedMs_ >= requiredTransitionMs)
        {
            currentHz_ = candidateHz_;
            confidence_ = confidence;
            candidateHz_ = 0.0f;
            candidateFrames_ = 0;
            candidateElapsedMs_ = 0.0f;
            result.changed = true;
        }
    }

    const float confidenceAlpha = 1.0f -
        std::exp(-frameDurationMs / 20.0f);
    confidence_ += confidenceAlpha * (confidence - confidence_);
    result.frequencyHz = currentHz_;
    result.confidence = confidence_;
    result.voiced = true;
    return result;
}

} // namespace tunex
