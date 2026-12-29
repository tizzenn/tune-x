# PSOLA pending grain queue

`PsolaPendingGrainQueue` holds synthesis events until the source history contains the complete right-hand side of each grain. This prevents a streaming renderer from trying to extract future source samples before the corresponding input has arrived.

Each event carries its synthesis output position, source grain center, source period and pitch ratio. The queue computes the required rightmost source sample using the same grain-width rule as `PsolaGrainGenerator`. Events are released in FIFO order only when that sample is available.

Storage is supplied by the caller. Enqueue validates the complete batch before writing, rejects unordered synthesis positions, and never partially enqueues on capacity failure. The queue does not generate events itself and does not render audio; it is the bridge between a source/synthesis event scheduler and the grain generator.
