# Vocal correction frame controller

`VocalCorrectionFrameController` is the frame-rate control join for the eventual audio pipeline. It calls `TimedAnalysisController` to align the YIN result and adjacent feature hops at the YIN window center, then calls `PitchCorrectionController` to quantize F0, apply Strength/Speed smoothing and map cents to a PSOLA ratio.

The returned `sample` tags both controls to the same absolute sample center:

- `pitchRatio` is the requested synthesis ratio; 1.0 means unchanged pitch.
- `regionWet` is the consonant/transient-safe permission for the final dry/wet mix.
- Unvoiced, low-confidence, or fully protected frames return unity pitch ratio and zero wet permission.
- Invalid timing clears both stateful controllers and returns an invalid safe output.

This is still analysis/control code, not an audio renderer. The pitch-mark pipeline separately produces absolute source landmarks. The eventual block coordinator must associate each control frame with the appropriate source-mark intervals and pass the ratio to the PSOLA renderer without calling any of these analysis routines from the real-time audio callback.
