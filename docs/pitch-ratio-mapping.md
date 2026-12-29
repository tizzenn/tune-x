# Pitch ratio mapping

`PitchRatioMapper` is the explicit boundary between the correction controller (cents) and the streaming PSOLA scheduler (playback ratio). It uses:

`ratio = 2^(correctionCents / 1200)`

The sign convention is preserved: positive cents produce a ratio above 1 and raise pitch; negative cents produce a ratio below 1 and lower pitch. Results are bounded to the scheduler's supported 0.25–4.0 range and report whether clamping occurred. Non-finite input is rejected rather than silently converted to unity.

This mapper does not smooth changes. Smoothing belongs upstream in `PitchCorrectionEngine`; the scheduler preserves phase across block boundaries when the ratio changes. It does not render audio itself.
