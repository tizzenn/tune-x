# Pitch-shifter evaluation: TD-PSOLA candidate

**Status:** experimental offline prototype exists; not approved for production and not connected to the MPC audio callback.

## Decision

Prototype time-domain pitch-synchronous overlap-add (TD-PSOLA) before attempting a phase vocoder or a dual-delay-line shifter.

The first target is a monophonic lead vocal. TD-PSOLA is a reasonable first candidate because it can change the spacing of vocal excitation periods while reusing short, pitch-synchronous waveform segments. This often retains the spectral envelope and therefore the perceived formant structure better than resampling the complete signal.

This is a testable engineering choice, not a claim that TD-PSOLA will automatically preserve formants or sound transparent. Its quality depends heavily on reliable pitch marks, voiced/unvoiced handling, transient handling and overlap-add normalization.

## Why not the other candidates first?

### Phase vocoder

A phase vocoder offers flexible pitch and time manipulation, but a useful implementation needs windowing, FFT/IFFT, phase propagation and transient management. Window sizes and overlap can introduce algorithmic latency, and phase smearing can damage consonants and vocal attacks. It remains a fallback if PSOLA cannot meet the quality requirements.

### Dual delay-line / modulated-delay shifter

This is comparatively inexpensive and can be useful for effects, but delay modulation and crossfades can create combing, transient smearing and audible modulation. It is not the preferred foundation for transparent, strong monophonic correction.

### Simple resampling

Changing playback rate changes pitch and duration together and shifts formants. It is not suitable as the main correction engine.

## Proposed prototype pipeline

Keep the prototype independent of the MPC SDK and audio callback until it passes deterministic tests.

1. **Input conditioning**
   - Read mono float samples.
   - Remove DC only if tests show it is beneficial.
   - Keep the original dry signal available for unvoiced regions and transients.

2. **Pitch-period / epoch analysis**
   - Use the existing F0 estimate as a period prior, not as the only source of pitch marks.
   - Derive candidate epochs from waveform periodicity and local excitation peaks.
   - Reject implausible marks and mark low-confidence regions as unvoiced.
   - Avoid assuming that a simple positive-going zero crossing is a reliable glottal epoch.

3. **Synchronous grain extraction**
   - Extract fixed-capacity, pitch-synchronous grains around accepted source epochs.
   - Use a smooth analysis window and preallocated storage.
   - Never allocate or resize memory in processing.

4. **Synthesis scheduling**
   - Generate synthesis epochs at the corrected target period.
   - Select source grains in temporal order, preserving the original vocal evolution.
   - Overlap-add with explicit window normalization to avoid level pumping.
   - Bound all searches and loops.

5. **Unvoiced / transient path**
   - Do not force periodic PSOLA onto breaths, fricatives and unvoiced consonants.
   - Blend or pass through the original signal when voicing confidence is insufficient.
   - Test plosives and consonant-to-vowel transitions separately.

6. **Output alignment**
   - Keep a fixed, documented latency.
   - Align dry and wet paths before Mix.
   - Make bypass behaviour deterministic and avoid a timing jump when bypass changes.

## Prototype constraints

- Fixed maximum buffer sizes and preallocated state.
- No heap allocation, file access, logging or blocking locks in the audio callback.
- No unbounded loops or data-dependent work without a strict upper bound.
- Handle invalid, missing and out-of-range pitch estimates safely.
- Do not silently clamp a bad pitch-mark sequence into audible output; fall back to dry audio.
- Keep pitch-shifting state separate from the current pitch-correction control engine, which only produces a cents correction signal.

## Test plan and acceptance gates

### Deterministic signal tests

1. Sine waves at 82.4, 110, 220, 440 and 880 Hz.
2. Harmonic-rich periodic signals with a weak or missing fundamental.
3. Slow and fast pitch glides.
4. Abrupt note changes and large correction intervals.
5. Vibrato with different rates and depths.
6. Silence, low-level noise and unvoiced noise bursts.
7. Impulse and short transient signals.
8. Alternating voiced and unvoiced segments.

Measure output F0, pitch error in cents, amplitude continuity, latency and CPU time. A sine-only pass is necessary but not sufficient.

### Vocal listening tests

Use dry, consented test recordings covering:
- sustained vowels;
- plosives and fricatives;
- breathy and creaky phonation;
- fast syllables;
- large upward and downward corrections;
- note transitions with vibrato.

Listen for buzz, clicks, phasiness, doubled pulses, consonant smearing, pumping and unstable formants.

### Hardware gate

Do not connect the prototype to the production callback or claim MPC compatibility until:
- native tests pass;
- ARM32 build and SDK validation pass;
- worst-case processing time is measured at supported block sizes;
- fixed latency is measured end-to-end;
- memory use remains bounded during long runs;
- the plugin is tested on an actual MPC Live II.

The ARM32 budget is the deciding constraint. Native desktop timing is not evidence of acceptable MPC performance.

## Open questions

- Best epoch detector for the expected vocal range.
- Whether epoch detection can be made robust enough without excessive lookahead.
- Grain length and window shape.
- Maximum supported correction interval before quality degrades.
- How to handle octave errors and rapid note transitions.
- Whether a hybrid PSOLA / dry-transient path is needed.
- Measured CPU and latency on the MPC Live II.

## Current implementation status

The following experimental pieces now exist independently of the MPC callback:

- Offline TD-PSOLA-style renderer driven by supplied pitch marks.
- Source-cycle landmark generator using a supplied F0 prior, plus a timed wrapper that converts overlapping analysis-window marks to absolute sample positions.
- Streaming synthesis-landmark scheduler with phase continuity across blocks.
- Fixed absolute-index source-audio history with linear interpolation.
- Windowed PSOLA grain extraction with explicit right-lookahead checks.
- Fixed-capacity overlap-add accumulation and normalization with a sequential output commitment boundary.
- A pending-grain FIFO and a block-level coordinator that joins scheduling, source history, lookahead, grain generation and overlap-add.

A synthetic streaming integration test now exercises a 200 Hz source at 8 kHz and verifies approximately doubled output cycle rate at a 2x pitch ratio. This is a useful functional check, not a quality or hardware result. The renderer is still not a production pitch shifter: robust voiced/unvoiced transitions, transient strategy, pitch-glide continuity, octave-error recovery, dry/wet latency integration, long-run stress testing, ARM32 profiling and callback integration remain outstanding. The offline 2x-upshift path also has a known failing synthetic test. None of these components is connected to the MPC audio callback; the plugin remains a transparent pass-through.
