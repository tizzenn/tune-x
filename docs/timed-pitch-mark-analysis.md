# Timed pitch-mark analysis

`TimedPitchMarkAnalyzer` wraps the F0-guided `PitchMarkGenerator` and converts local analysis-window offsets into absolute sample positions using the window's absolute start sample. It is intended to run after YIN supplies a valid F0 estimate.

Overlapping analysis windows can produce duplicate or older marks. The downstream streaming scheduler ignores marks at or before its last accepted source mark, preserving a continuous timeline.

The analyzer uses fixed internal scratch storage and caller-owned output marks. It does not estimate F0 itself. The underlying landmark generator follows waveform-cycle similarity using the supplied F0 prior; it does not guarantee glottal epochs. Voiced/unvoiced gating, confidence validation and ARM32 suitability remain open validation work.
