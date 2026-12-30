# TUNE-X — Real-vocal validation protocol

**Status:** protocol only. No recorded-vocal result is implied by synthetic tests or CI.

## Purpose

Validate audible correction quality, tracking stability, transient preservation, latency and resource use on real voices before claiming production readiness or AIR Vocal Tuner parity.

## Source material

- Record dry, unprocessed mono vocal takes as 24-bit WAV at 48 kHz where the interface and host support it. Also retain a 44.1 kHz copy/session for sample-rate coverage.
- Disable input effects, automatic gain control, noise suppression, pitch correction and time correction. Avoid clipping; target peaks around -12 to -6 dBFS and keep the microphone/preamp position unchanged across takes.
- Keep each source take unchanged and process copies through TUNE-X and the reference tuner. Preserve the original files and document any edits.
- Use the same key, scale and reference frequency for both processors. Match output loudness before blind comparison; do not assume similarly named controls have identical calibration.

## Required vocal passages

1. Sustained vowels across low, middle and high comfortable notes, with both steady pitch and natural vibrato.
2. Deliberately flat and sharp notes held long enough to measure correction direction and settling.
3. Slow slides and portamento through scale boundaries, including notes between permitted scale tones.
4. Fast rhythmic speech/rap with dense consonants, plosives, sibilants and short syllables.
5. Breath-only, whispered and unvoiced consonant passages to check that the detector does not create pitched artifacts.
6. Vocal fry/creaky onsets, note endings, register transitions and octave-like jumps.
7. Quiet and loud takes, plus the lowest and highest intended vocal ranges.

## Comparison procedure

- Run each take through Musical, Melodic and Hard Tune modes, first with a neutral/default preset and then with the five factory presets where useful.
- Test at least one conservative and one aggressive Detection setting; record the exact profile and parameter values.
- Use identical key, scale, reference tuning and source alignment. Capture the unprocessed source, TUNE-X output and reference output.
- Blind and randomize A/B order. Level-match within 0.2 dB before listening; keep any loudness matching outside the plugin.
- Repeat critical takes at 44.1 and 48 kHz and with more than one callback block size.

## Measurements

| Area | Record |
|---|---|
| Pitch | Median/95th-percentile cents error on sustained targets; wrong-note and octave-error rate |
| Response | Time from a stable pitch change to a stable corrected note; report analysis and algorithmic latency separately |
| Musicality | Vibrato depth/rate retained, glide continuity, note chatter and audible stepping |
| Artifacts | Graininess, transient smearing, phasey/metallic tone, pumping, clicks and dropouts |
| Speech | Consonant intelligibility, breath preservation, plosive/sibilant distortion |
| Level | Input/output peak and RMS; bypass level match; clipping and headroom |
| Runtime | Callback worst-case time, average CPU, memory, underruns and thermal behavior on target hardware |

## Release gates

- No clipping, NaNs, denormals, callback allocation, locks, logging or I/O in the audio process path.
- Dry/wet and bypass remain sample-aligned; verify the declared 2048-sample latency with an impulse at every supported host rate.
- No material loss of intelligibility or transient integrity on fast speech.
- No frequent wrong-note or octave errors on the intended vocal range.
- Musical, Melodic and Hard Tune must be audibly distinct and predictable.
- Worst-case CPU and stability must be measured on the physical MPC Live II, not inferred from desktop simulation or ARM compilation.
- AIR comparison claims require matched, level-controlled blind listening and documented results; CI passing is not an equivalence result.

## Result record template

For each take, record: anonymous take ID, sample rate, input peak/RMS, vocal passage, intended key/scale, processor/mode/preset, parameter values, measured latency, pitch metrics, artifact notes, listener preference and target-device CPU/runtime observations.

Do not store private recordings in the public source repository. Keep source audio and any identifying notes in the user's private storage; commit only anonymized aggregate measurements and non-sensitive test conclusions.