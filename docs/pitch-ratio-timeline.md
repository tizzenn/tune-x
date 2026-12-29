# Pitch-ratio control timeline

`PitchRatioTimeline` stores synchronized `pitchRatio` and `regionWet` values at absolute analysis-frame centers. A mark time between two known frames is interpolated in log-ratio space (equivalent to linear interpolation in cents) and linearly for wet permission.

The timeline deliberately rejects extrapolation. A source landmark earlier than the oldest retained frame or later than the newest frame must wait for more control history; it must not receive a stale ratio. The fixed-capacity ring overwrites its oldest frame when full, so callers must size it to retain enough history for the analysis-window and pitch-mark lookahead.

This stage is not yet wired into `StreamingPsolaRenderer`. The next integration step is to query one control per source landmark and pass the resulting per-interval ratios through the scheduler and grain event queue.
