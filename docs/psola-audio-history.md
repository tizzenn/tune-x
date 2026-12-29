# PSOLA audio history

`PsolaAudioHistory` is a fixed-capacity mono circular buffer for the source audio needed by future PSOLA grains. The caller supplies its storage during configuration; writes and reads perform no allocation.

Every sample is addressed by an absolute input sample index. This allows grain scheduling and audio blocks to share one timeline without confusing local block offsets. The buffer retains the newest `capacity` samples, supports windows that cross the physical ring boundary, and refuses reads when any part of a grain has not arrived yet or has already been overwritten.

A discontinuity in the incoming absolute sample index starts a new history segment, invalidating stale samples. The renderer must wait until the required right-hand lookahead is available before copying and rendering a grain.

This is buffer infrastructure only. It does not window, shift, overlap-add, normalize or output audio. The eventual renderer must size the history for its maximum grain radius plus lookahead and must include that lookahead in reported latency.
