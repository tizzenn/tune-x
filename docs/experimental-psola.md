# Legacy offline PSOLA experiments

`TdPsolaPrototype` and `OfflinePsolaPipeline` are earlier offline experiments. They are not used by the current streaming renderer or the end-to-end vocal path.

Their historical synthetic tests still expose unresolved 2x and unity-ratio behavior. Those tests have therefore been removed from the required CI path rather than masking their failures with `continue-on-error`. The current gating coverage is provided by:

- `StreamingPsolaRenderer` block and pitch-ratio tests;
- `PsolaControlCoordinator` and timeline tests;
- `VocalCorrectionBlockPipeline` latency/mix tests;
- `test_vocal_correction_end_to_end.cpp`, which drives timed analysis controls into streaming PSOLA and verifies a synthetic 210 Hz voice is shifted toward 220 Hz.

The old files and tests remain available for investigation. They must not be treated as evidence that the streaming renderer is validated on real vocals or on MPC ARM32 hardware.
