# Pitch-ratio control timeline

`PitchRatioTimeline` stores synchronized `pitchRatio` and `regionWet` values at absolute analysis-frame centers. A mark time between two known frames is interpolated in log-ratio space (equivalent to linear interpolation in cents) and linearly for wet permission.

The timeline deliberately rejects extrapolation. A source landmark earlier than the oldest retained frame or later than the newest frame must wait for more control history; it must not receive a stale ratio. The fixed-capacity ring overwrites its oldest frame when full, so callers must size it to retain enough history for the analysis-window and pitch-mark lookahead.

`StreamingPsolaScheduler` now has a `processWithRatios()` API that accepts one ratio per source landmark. The ratio at `sourceMarks[i]` controls the interval ending at that mark; phase is carried across ratio changes and block boundaries. The constant-ratio API remains available for existing callers. The renderer and pending-grain event queue still need the corresponding per-event ratio wiring before the timeline can drive rendered audio.
