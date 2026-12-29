# Streaming PSOLA scheduler

`StreamingPsolaScheduler` converts source-cycle landmark positions into a denser or sparser synthesis-landmark timeline. It accepts absolute sample positions, keeps its fractional cycle phase between calls, and ignores a repeated first landmark at a host-block boundary.

For each source interval it accumulates the requested pitch ratio. Every integer phase crossing emits a synthesis landmark at the corresponding fractional position inside that interval:

- ratio 1.0: one synthesis landmark per source cycle;
- ratio 2.0: two synthesis landmarks per source cycle;
- ratio 0.5: one synthesis landmark for every two source cycles.

Optional parallel output arrays provide the source center and measured source period for each synthesis event, allowing the event to be transferred into the pending-grain queue. The scheduler validates monotonic input, finite ratios in the conservative 0.25–4.0 range, and caller-provided output capacity. Capacity failure resets the state rather than leaving a partially advanced timeline. It performs no allocation and does not own audio buffers.

**Important limitation:** this is not yet a pitch shifter. It schedules synthesis grain centres only. A streaming renderer still needs source-history buffering, windowed grain overlap-add, normalization, fixed lookahead/latency, and tests for transients, voiced/unvoiced transitions, pitch bends and block-size changes. The offline PSOLA prototype remains separate and is not promoted to real-time use by this scheduler.
