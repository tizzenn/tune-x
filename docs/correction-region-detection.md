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
