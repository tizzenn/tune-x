# Pitch correction controller

`PitchCorrectionController` joins `PitchCorrectionEngine` and `PitchRatioMapper` into one frame-rate control stage:

`detected F0 → scale quantization + Strength/Speed smoothing → correction cents → bounded pitch ratio`

The output ratio uses the scheduler convention: values above 1 raise pitch and values below 1 lower it. The controller performs no audio processing, allocation, or scheduling; callers pass the resulting ratio to `StreamingPsolaScheduler` when source pitch marks are available. Invalid pitch or invalid configuration returns an invalid output with unity ratio, so callers can fail safely to dry.

This stage does not decide whether a region should be wet. `TimedAnalysisController` and `CorrectionRegionDetector` provide that independent consonant/transient protection signal for the later mix stage.
