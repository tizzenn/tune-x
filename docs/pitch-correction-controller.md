# Pitch correction controller

`PitchCorrectionController` joins `NoteTracker`, `PitchCorrectionEngine` and `PitchRatioMapper` into one frame-rate control stage:

`detected F0 + confidence → octave/glitch stabilization → scale quantization + Strength/Speed smoothing → correction cents → bounded pitch ratio`

The tracker rejects isolated jumps larger than 120 cents and requires at least two agreeing frames and 10–30 ms of elapsed confirmation time, scaled by Tracking. This keeps transition response substantially consistent when host analysis block sizes change. Small vibrato and pitch movement are smoothed in log-frequency space. The raw detected frequency and stabilized frequency are both returned for diagnostics.

The output ratio uses the scheduler convention: values above 1 raise pitch and values below 1 lower it. The controller performs no audio processing, allocation, or scheduling; callers pass the resulting ratio to the streaming PSOLA control path when source pitch marks are available. Invalid pitch or configuration returns an invalid output with unity ratio, so callers can fail safely to dry.

This stage does not decide whether a region should be wet. `TimedAnalysisController` and `CorrectionRegionDetector` provide that independent consonant/transient protection signal for the later mix stage.


## Humanize behavior

The Humanize control retains the fast pitch movement around the stabilized F0. The controller measures the residual between detected F0 and tracked F0 in cents. At 0% Humanize, that residual is fully included in the correction request (at the current Strength); at 100%, the residual is retained in the output and is not chased by the pitch correction. Intermediate values interpolate between those behaviors. Strength remains authoritative: at 0% Strength, Humanize cannot create a pitch shift. This is a first deterministic implementation; the range and feel still need listening tests on vibrato, scoops and note transitions.


## Confidence smoothing

The note tracker smooths detector confidence with a 20 ms one-pole response using elapsed frame time. Confidence is updated once per frame and the returned value is the smoothed state, not the raw YIN confidence. Non-finite confidence or frame duration is handled safely. This avoids frame-rate-dependent double updates. The smoothed confidence is exposed in the tracker result; the current correction controller does not yet use it as a region gate.


## Vibrato preservation

The Vibrato control is independent of Humanize. A fixed-memory detector analyses the raw-versus-tracked pitch residual for sustained periodic modulation in the 3–9 Hz range, requiring at least two cycles and a minimum modulation amplitude. Its confidence scales how much periodic residual is retained; Humanize continues to preserve general pitch movement. This is a conservative periodicity heuristic, not a full voice/vibrato model, and requires validation on real vocal recordings.
