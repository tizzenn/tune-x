#include "FormantTracker.h"
#include <algorithm>
#include <cmath>

namespace tunex
{
namespace
{
constexpr float kMinimumCandidateConfidence = 0.18f;
constexpr float kReleaseMs = 80.0f;
constexpr float kSmoothingMs = 35.0f;
constexpr float kMinimumMatchHz = 100.0f;
constexpr float kRelativeMatch = 0.22f;
}

bool FormantTracker::configure(float sampleRate) noexcept
{
    if (!std::isfinite(sampleRate) || sampleRate < 8000.0f ||
        sampleRate > 48000.0f)
    {
        reset();
        return false;
    }
    sampleRate_ = sampleRate;
    configured_ = true;
    reset();
    return true;
}

void FormantTracker::reset() noexcept
{
    for (auto& track : tracks_)
        track = Track{};
}

FormantTracker::Result FormantTracker::process(
    const FormantEnvelopeAnalyzer::Result& frame) noexcept
{
    Result output;
    output.centerSample = frame.centerSample;
    if (!configured_ || !frame.valid || frame.formantCount < 0 ||
        frame.formantCount > MaxFormants)
        return output;

    bool used[MaxFormants]{};
    const float dtMs = 1000.0f / sampleRate_;
    const float alpha = 1.0f - std::exp(-dtMs / kSmoothingMs);

    // Match each existing track to its nearest unused candidate. A bounded
    // frequency gate prevents a vowel transition from dragging a track away.
    for (auto& track : tracks_)
    {
        if (!track.active)
            continue;
        int best = -1;
        float bestDistance = 1.0e9f;
        for (int candidate = 0; candidate < frame.formantCount; ++candidate)
        {
            if (used[candidate])
                continue;
            const auto& value = frame.formants[candidate];
            if (!std::isfinite(value.frequencyHz) ||
                !std::isfinite(value.bandwidthHz) ||
                !std::isfinite(value.confidence) ||
                value.frequencyHz <= 0.0f ||
                value.confidence < kMinimumCandidateConfidence)
                continue;
            const float distance = std::fabs(value.frequencyHz - track.frequencyHz);
            const float gate = std::max(kMinimumMatchHz,
                                        track.frequencyHz * kRelativeMatch);
            if (distance <= gate && distance < bestDistance)
            {
                best = candidate;
                bestDistance = distance;
            }
        }

        if (best >= 0)
        {
            const auto& value = frame.formants[best];
            used[best] = true;
            track.frequencyHz += alpha * (value.frequencyHz - track.frequencyHz);
            track.bandwidthHz += alpha * (value.bandwidthHz - track.bandwidthHz);
            track.confidence += alpha * (value.confidence - track.confidence);
            track.lastSeenSample = frame.centerSample;
        }
        else
        {
            const std::uint64_t elapsed = frame.centerSample >= track.lastSeenSample
                ? frame.centerSample - track.lastSeenSample : 0;
            if (static_cast<double>(elapsed) * 1000.0 / sampleRate_ >
                kReleaseMs)
                track = Track{};
            else
                track.confidence *= 0.82f;
        }
    }

    // Fill empty slots with the strongest unmatched candidates.
    for (int slot = 0; slot < MaxFormants; ++slot)
    {
        if (tracks_[slot].active)
            continue;
        int best = -1;
        float bestConfidence = kMinimumCandidateConfidence;
        for (int candidate = 0; candidate < frame.formantCount; ++candidate)
        {
            const auto& value = frame.formants[candidate];
            if (used[candidate] || !std::isfinite(value.frequencyHz) ||
                !std::isfinite(value.bandwidthHz) ||
                !std::isfinite(value.confidence) ||
                value.frequencyHz <= 0.0f ||
                value.bandwidthHz <= 0.0f)
                continue;
            if (value.confidence > bestConfidence)
            {
                best = candidate;
                bestConfidence = value.confidence;
            }
        }
        if (best >= 0)
        {
            const auto& value = frame.formants[best];
            tracks_[slot] = Track{true, value.frequencyHz, value.bandwidthHz,
                                  value.confidence, frame.centerSample};
            used[best] = true;
        }
    }

    for (const auto& track : tracks_)
    {
        if (!track.active)
            continue;
        output.formants[output.formantCount++] = track;
    }
    std::sort(output.formants, output.formants + output.formantCount,
              [](const Track& a, const Track& b)
              {
                  return a.frequencyHz < b.frequencyHz;
              });
    return output;
}
}
