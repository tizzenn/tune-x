# Correction-region detection

CorrectionRegionDetector creates a smoothed wet/dry control value for the pitch-correction path. It is intended to keep non-periodic consonants, breaths and strong attacks closer to the original signal.

## Inputs

The caller supplies one analysis result per hop:

- voiced and pitchConfidence from the pitch detector;
- highFrequencyRatio, a normalized estimate of upper-band energy;
- transientStrength, a normalized frame-to-frame attack measure.

The module combines these features into a target wet amount. High upper-band energy and strong transients reduce correction even when a pitch estimate is present. A short dry-release time protects sharp consonants; a slower wet-attack time avoids abrupt re-entry.

## Important limits

This is a control-signal prototype, not a phoneme recognizer or a complete voiced/unvoiced classifier. High-frequency energy can also occur in voiced sounds, and some consonants are not especially high-frequency. Feature extraction, thresholds and time constants need tuning against real vocal recordings.

The module does not process audio, generate pitch marks, or invoke PSOLA. The caller must apply its output as a smooth crossfade between dry and corrected audio. It uses no dynamic allocation and has bounded constant-time work per analysis hop.

## Feature extraction

CorrectionFeatureExtractor processes new, non-overlapping hops (not the same overlapping YIN analysis window repeatedly). It estimates the upper-band energy ratio with a one-pole high-pass residual and detects sudden RMS rises against a slowly moving envelope. These are inexpensive heuristics, not definitive consonant labels. `processHopAt()` can attach the absolute start, center and end sample indices to each feature result. `AnalysisScheduler::WindowTiming` reports the same timing convention for each overlapping YIN window. Compare these sample indices rather than assuming that a feature hop and the latest YIN result describe the same instant: a YIN window is centered well before its completion edge. `TimedFeatureAligner` now interpolates RMS and upper-band ratio between the two hop centers surrounding the YIN window center, while taking the stronger transient value so an attack is not diluted. It refuses extrapolation when either side is missing. This requires the later feature hop to be available, introducing up to one hop of lookahead; that delay must be included in the eventual latency measurement and compensation before the dry/wet blend.

## Current synthetic checks

The DSP suite checks that a stable 220 Hz periodic tone produces a low upper-band ratio and that deterministic broadband, fricative-like noise raises it. It also checks that a high-frequency frame quickly attenuates the wet region after a voiced region has opened. These tests validate the feature/control plumbing only: they do not establish reliable phoneme recognition or natural consonant handling on recorded speech. Real vocal recordings and listening tests are still required before tuning the thresholds for release.
