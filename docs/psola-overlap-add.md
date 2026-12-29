# PSOLA overlap-add buffer

`PsolaOverlapAddBuffer` accumulates windowed grain samples and matching window weights in caller-owned circular arrays. Absolute sample tags prevent stale ring contents from being mistaken for pending audio after wraparound.

The caller initializes the output timeline with `reset(firstOutputSample)`, adds grains whose full support lies inside the pending ring, then reads sequential blocks. Each output sample is the sum of weighted grain samples divided by the sum of window weights. Samples with no grain contribution use the caller-provided dry fallback, or zero when no fallback is supplied.

The read pointer is a commitment boundary: grains touching samples before it are rejected. The caller must only read a block after all analysis, grain lookahead and scheduling work that could contribute to it is complete. This class does not decide when a block is safe to commit and does not provide latency compensation itself.

All storage is supplied by the caller; no allocation occurs in configure, addGrain or readBlock. The implementation is mono and intended as a building block, not yet an integrated streaming effect.
