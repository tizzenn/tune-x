# PSOLA control coordinator

`PsolaControlCoordinator` is the bridge from `PitchRatioTimeline` to `StreamingPsolaRenderer`. For each absolute source landmark it batch-queries the ratio and wet permission, then sends the per-mark ratio array to `processInputBlockWithRatios()`. The renderer preserves each event's ratio through the scheduler and pending-grain queue into the grain generator.

If any source mark lies outside the retained control timeline, the coordinator does not partially apply stale or extrapolated settings. It substitutes unity ratios for the complete mark batch and sets all corresponding wet permissions to zero. This permits the renderer to keep its source history and event timeline advancing without applying an unsupported correction. The caller must use the returned `controlsAvailable` flag and keep audio dry for that block.

The coordinator uses caller-owned fixed scratch arrays and performs no allocation. It does not own the renderer, dry-delay line, output buffers or mix stage. The final block-level mix and latency alignment remain separate work.
