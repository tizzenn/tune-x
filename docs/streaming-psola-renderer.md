# Streaming PSOLA renderer coordinator

`StreamingPsolaRenderer` is the first orchestration layer joining the streaming PSOLA building blocks:

1. append incoming mono samples to absolute-index source history;
2. accept absolute source-cycle marks from the upstream pitch-mark stage;
3. schedule synthesis marks while retaining phase across blocks;
4. enqueue source/synthesis events until right-hand grain lookahead is available;
5. generate windowed grains and add them to the normalized overlap-add ring;
6. expose a conservative output commitment boundary and reject reads beyond it.

The caller supplies all storage, including the source history, overlap-add arrays, event queue, scheduler scratch arrays and grain buffers. The coordinator performs no allocation. Output latency is explicitly configured and added to synthesis positions; the dry fallback passed to `readOutputBlock` must be aligned to that same output timeline.

The coordinator is not connected to YIN, the MPC callback or the production mix stage. The pitch-mark stage must supply absolute sample positions. It is still a mono prototype and needs tests for pitch glides, mark jitter, transient/unvoiced transitions, variable block sizes, queue overflow, long-running wraparound and ARM32 CPU/latency before it can be considered production-ready.
