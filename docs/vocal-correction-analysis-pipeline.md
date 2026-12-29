# Vocal correction analysis pipeline

`VocalCorrectionAnalysisPipeline` now combines the analysis-side components into one frame-rate operation:

1. YIN pitch and its absolute window timing enter `VocalCorrectionFrameController`.
2. `TimedAnalysisController` aligns the surrounding feature hops to the YIN center and computes consonant/transient protection.
3. `PitchCorrectionController` turns voiced F0 into a scale-corrected, smoothed pitch ratio.
4. `TimedPitchMarkPipeline` turns the same timed F0 window into absolute waveform-cycle landmarks and removes overlap duplicates.
5. The synchronized ratio and wet permission are written to `PitchRatioTimeline` at the YIN center sample.

All persistent and scratch memory is fixed/caller-owned; this layer performs no dynamic allocation. An unvoiced or low-confidence frame produces unity ratio and zero wet permission and requests a renderer reset. Invalid timing or a non-monotonic control timestamp fails closed and clears continuity.

This is still analysis-side coordination, not the complete real-time plugin. The mark pipeline emits only landmarks at or before the current YIN center, holding later landmarks for a future overlapping frame so that adjacent timeline controls can bracket them. The caller must still ensure the renderer only consumes source marks for which the timeline has control coverage. The mark generator is F0-guided and remains an experimental waveform landmark tracker, not a robust glottal-epoch detector. No audio callback integration or ARM32 performance claim is made.
