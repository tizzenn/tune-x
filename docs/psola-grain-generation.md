# PSOLA grain generation

`PsolaGrainGenerator` extracts and windows one source grain from `PsolaAudioHistory`. It uses the same basic TD-PSOLA geometry as the offline prototype: the output half-width is the synthesis period, while source positions advance by `pitchRatio` for every output sample.

The generated arrays are ready for a later overlap-add stage:
- `weightedSamples[i]` contains the interpolated source sample multiplied by the cosine window;
- `windowWeights[i]` contains the matching window coefficient.

The generator uses linear interpolation and caller-owned output arrays. It refuses to generate a grain unless the complete source interval is retained, including the right-hand lookahead. No partial grain is reported as valid.

This is still not a complete streaming pitch shifter. Grain scheduling, overlap-add accumulation/normalization, safe output commitment, dry fallback, and latency accounting remain separate tasks. The grain generator is not connected to the MPC callback.
