# Pitch correction controller

`PitchCorrectionController` joins `NoteTracker`, `PitchCorrectionEngine` and `PitchRatioMapper` into one frame-rate control stage:

`detected F0 + confidence → octave/glitch stabilization → scale quantization + Strength/Speed smoothing → correction cents → bounded pitch ratio`

The tracker rejects isolated jumps larger than 120 cents and requires three agreeing frames before accepting a large transition. Small vibrato and pitch movement are smoothed in log-frequency space. The raw detected frequency and stabilized frequency are both returned for diagnostics.

The output ratio uses the scheduler convention: values above 1 raise pitch and values below 1 lower it. The controller performs no audio processing, allocation, or scheduling; callers pass the resulting ratio to the streaming PSOLA control path when source pitch marks are available. Invalid pitch or configuration returns an invalid output with unity ratio, so callers can fail safely to dry.

This stage does not decide whether a region should be wet. `TimedAnalysisController` and `CorrectionRegionDetector` provide that independent consonant/transient protection signal for the later mix stage.
