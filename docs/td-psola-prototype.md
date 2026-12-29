# TD-PSOLA prototype: first isolated renderer

**Status:** experimental implementation; not approved for production and not connected to the MPC callback.

## What is implemented

`TdPsolaPrototype` is a bounded, offline renderer driven by caller-supplied source pitch marks. It is intentionally separated from the YIN detector and from the plugin audio callback.

For each interior source epoch it:
1. estimates the local source period from adjacent pitch marks;
2. derives a synthesis period from the requested pitch ratio;
3. extracts a pitch-synchronous grain using linear interpolation;
4. places the grain at the synthesis epoch;
5. overlap-adds the grains and normalizes by the accumulated window.

A ratio above 1 raises pitch; a ratio below 1 lowers pitch. The current supported range is 0.5 to 2.0.

The renderer uses fixed-capacity normalization storage (`MaxFrames = 8192`), has bounded loops, and performs no dynamic allocation. Invalid mark sequences and unsupported inputs fall back to a dry copy where the input/output contract permits it.

## What is not implemented

- Automatic epoch / pitch-mark detection.
- Voiced/unvoiced classification or transient preservation.
- A streaming ring-buffer interface or a documented production latency.
- Formant compensation or a perceptual-quality guarantee.
- Integration with `PitchCorrectionEngine`, `TuneX.cpp`, or the MPC callback.
- ARM32 worst-case CPU profiling or validation on physical MPC hardware.

This first version uses a simple interpolated grain extraction. It is a useful algorithmic probe, not yet a complete high-quality vocal TD-PSOLA implementation.

## Current synthetic tests

The test target checks:
- a 220 Hz sine shifted upward with a 2.0 ratio;
- the same sine shifted downward with a 0.5 ratio;
- missing pitch marks falling back to dry input;
- non-monotonic pitch marks falling back to dry input.

These tests only verify basic periodic-signal behaviour. They do not establish quality on real voice, consonants, glides, vibrato, or noisy recordings.

## Next engineering gates

1. Run the synthetic tests in CI and inspect the actual results.
2. Add harmonic-rich and varying-period test signals.
3. Evaluate amplitude continuity and boundary behaviour.
4. Design and test an automatic epoch detector independently.
5. Only then consider a streaming implementation and profiling on ARM32.

Do not connect this renderer to the production callback until the complete voiced/unvoiced, transient, latency, CPU, and hardware gates in [pitch-shifter evaluation](pitch-shifter-evaluation.md) are met.
