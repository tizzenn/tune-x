# Streaming pitch-shifter prototype

`StreamingPitchShifter` is the first stateful, block-streaming pitch-shift experiment. It uses two read heads over a caller-owned circular delay buffer and crossfades them with complementary periodic windows. The read-head slope is derived from the requested pitch ratio.

## Current contract

- Mono input/output; in-place block processing is supported.
- Caller supplies all delay memory in `prepare()`; no heap allocation occurs in `process()`.
- Ratio is limited to 0.5–2.0.
- Unity ratio is transparent while keeping the delay history warm.
- Delay range is currently fixed at 12–40 ms; reported baseline latency is the minimum delay.
- Linear interpolation is used between delay-buffer samples.
- The class is experimental and is not connected to the MPC callback.

## Known limitations

This dual-delay technique changes pitch by continuously moving read heads, so it also introduces modulation/chorusing and can smear transients. The current version has no ratio smoothing, formant preservation, voiced/unvoiced gating, stereo linking, or adaptive delay range. Its reported baseline delay is not a substitute for measuring the complete wet-path latency, including analysis lookahead and any future buffering.

Before integration it needs objective tests beyond zero-crossing frequency (spectral purity, amplitude modulation, transient response, ratio changes, DC/near-Nyquist behavior), listening tests on real vocal material, and CPU/latency measurements on the MPC Live II ARM32 target. A production candidate may require a more transparent PSOLA or phase-vocoder implementation.


## Test status

The standalone test in `plugins/TuneX/tests/test_streaming_pitch_shifter.cpp` is retained as a diagnostic experiment, but it is intentionally not a blocking CI test. Its current octave-up and unity-frequency assertions are not met reliably by this dual-delay design. The production correction path is the streaming PSOLA pipeline, which has its own end-to-end pitch test. The prototype must not be used as evidence that TUNE-X's production pitch correction is ready.
