# PSOLA control coordinator

`PsolaControlCoordinator` is the bridge from `PitchRatioTimeline` to `StreamingPsolaRenderer`. For each absolute source landmark it queries the ratio and wet permission, then sends the per-mark ratio array to `processInputBlockWithRatios()`. The renderer preserves each event's ratio through the scheduler and pending-grain queue into the grain generator.

Control availability is evaluated per landmark. If a mark lies outside the retained timeline, only that mark receives a unity ratio and zero wet permission; covered neighboring marks retain their interpolated values. `controlsAvailable` is false unless every mark was covered, and `availableControlCount` reports how many were. This lets the source history and event timeline keep advancing without applying stale or extrapolated correction to uncovered material.

For the final audio blend, query `PitchRatioTimeline::queryWetEnvelope()` over the output block and pass the resulting caller-owned array to `CorrectionMixStage::processWithWetEnvelope()`. That keeps consonant protection sample-accurate within the block. The caller must still ensure that the dry delay and PSOLA wet output share the same measured latency and absolute output timeline.

The coordinator uses caller-owned fixed scratch arrays and performs no allocation. It does not own the renderer, dry-delay line, output buffers or mix stage. The final top-level block processor and MPC callback integration remain separate work.
