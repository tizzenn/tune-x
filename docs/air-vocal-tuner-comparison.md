# AIR Vocal Tuner comparison and acceptance plan

**Purpose:** use AIR Vocal Tuner as the direct MPC reference for TUNE-X. This document defines a fair comparison and engineering gates; it does not claim that TUNE-X currently matches AIR.

## Reference facts

AIR describes Vocal Tuner as automatic pitch correction for MPC standalone and MPC Desktop, ranging from discreet correction to robotic effects. Its official product page highlights detection behaviour, key, scale and retune time:
- https://www.airmusictech.com/effects/vocal-tuner/

The MPC 2.14 user guide lists these Vocal Tuner controls and ranges:
- Detection: Unworried, Default, Selective, Picky, Blind.
- Voice Range: Very Low, Low, Mid, Mid High, Very High.
- Key: A–G#.
- Scale: Major, Minor, Harmonic Minor, Melodic Minor, Dorian, Phrygian, Lydian, Mixolydian, Locrian, Chromatic, Pentatonic, Major Triad, Minor Triad, Root.
- Retune Time: 1–1000 ms (32 ms default).
- Reference: 420–460 Hz (440 Hz default).

Official manual: https://cdn.inmusicbrands.com/akai/214SMPCSTEMS/MPC%20Software%20-%20User%20Guide%20-%20v2.14.pdf (AIR Vocal Tuner section, printed page 246).

## Current TUNE-X comparison

| Area | AIR Vocal Tuner reference | TUNE-X current status |
|---|---|---|
| Host | MPC standalone and MPC Desktop | MPC external-plugin target; SDK builds and desktop host simulation pass |
| Detection | Five named detection behaviours | Continuous Detection control connected to YIN threshold and voiced-region confidence; not yet mapped to five comparable behaviours |
| Voice range | Five named ranges | Range limits exist in analysis; full user-facing range behaviour still needs validation |
| Key / scale | Broad scale list including modes, pentatonic and triads | Key, major/minor variants and custom 12-note masks; parity with AIR's full list is incomplete |
| Retune | 1–1000 ms | Speed and mode response curves; no verified milliseconds-equivalent mapping yet |
| Reference | 420–460 Hz | Reference tuning is supported in quantization |
| Natural / robotic | Product claims discreet through robotic correction | Musical, Melodic and Hard Tune response paths exist, but audible differentiation needs real-voice testing |
| Formants | No dedicated formant control listed in the Vocal Tuner parameter table | Dedicated formant processing is not implemented |
| Vibrato | No dedicated vibrato control listed in the Vocal Tuner parameter table | User-facing Vibrato control is not yet connected |
| Latency / CPU | Not specified in the cited MPC parameter table | TUNE-X declares 2048 samples; ARM32 real-time performance and measured end-to-end latency are unknown |

Do not infer that a control absent from the published parameter table is impossible internally. The table records the exposed controls in the cited guide only.

## Fair A/B protocol

### Capture once, process twice

1. Record one dry mono vocal take at 24-bit / 44.1 kHz or higher, with peaks below -6 dBFS. Keep the original file unchanged.
2. Process that exact file through AIR Vocal Tuner and TUNE-X in the same MPC project, same input level, same sample rate and same downstream chain (preferably no downstream processing for the first pass).
3. Use identical Key, Scale and Reference (440 Hz). Match correction aggressiveness by measured output pitch error, not by assuming that a Speed percentage equals AIR milliseconds.
4. Print the two outputs without normalization, then loudness-match copies for blind listening. Preserve the unmodified prints for level and latency measurements.
5. Randomize labels before listening. Include an unprocessed dry reference.

### Required vocal material

- Stable sustained vowel, initially close to pitch.
- Sustained vowel with a deliberate 100–300 cent offset.
- Upward and downward note transitions.
- Fast melodic-rap syllables with plosives and fricatives.
- Breathiness, creaky onset and low-volume phrases.
- Vibrato, slides and intentional expressive pitch movement.
- A phrase with a large pitch jump and a short unvoiced gap.

Use a consented recording made specifically for testing. Do not distribute the voice recording without permission.

### Measurements

For each print, record:
- Median and 95th-percentile residual pitch error (cents) on voiced frames.
- Wrong-note and octave-error rate.
- Time to settle after a note transition.
- Pitch instability / unintended modulation on sustained notes.
- Consonant and breath attenuation relative to dry.
- Clicks, buzz, doubled pulses, phasiness and pumping, rated in blind listening.
- True end-to-end latency, measured by an impulse / loopback method.
- Worst-case CPU and memory on the actual MPC Live II, not only the desktop simulator.

Do not use a single synthetic sine or harmonic test as a quality verdict.

## TUNE-X engineering gates against AIR

### Gate 1 — parity of essential controls
- Expose equivalent voice-range choices and complete the useful scale set (including Dorian, Phrygian, Lydian, Mixolydian, Locrian, pentatonic, major/minor triads and root-only).
- Define and document how Detection settings relate to AIR's five behaviours. Prefer named profiles over a vague percentage if that proves clearer in use.
- Calibrate Speed against measured retune times; publish the response curve rather than claiming direct equivalence.
- Keep Key, Scale and Reference independent of preset selection.

### Gate 2 — audible correction quality
- Pass upward and downward correction tests on real vocal phrases.
- Preserve intentional slides and vibrato when Musical mode is selected.
- Make Hard Tune audibly fast and stable without clicks or unstable note decisions.
- Avoid needless waveform rewriting when the input is already in tune.
- Keep consonants and breaths recognizably intact.

### Gate 3 — MPC hardware suitability
- Measure callback worst-case time at supported block sizes on the MPC Live II.
- Measure end-to-end latency on hardware.
- Run a long-session stability test and check memory remains bounded.
- Test bypass, preset changes and parameter automation while audio is running.

### Gate 4 — meaningful differentiation
Only after parity and quality gates, complete the additional TUNE-X controls:
- Formant preservation and a musically useful formant-shift stage.
- Vibrato handling with an explicit preserve/reduce control.
- Humanize behaviour validated on real expressive vocals.
- Independent Tracking control with documented trade-offs.

## Current decision

The current streaming PSOLA implementation is a research candidate, not a locked production algorithm. Keep it only if the real-vocal A/B demonstrates acceptable quality and ARM32 performance. If it fails, benchmark a hybrid PSOLA/transient path and a phase-vocoder alternative rather than weakening the acceptance tests.

**Release rule:** green CI, native/ARM builds and desktop host simulation are necessary integration checks, not evidence that TUNE-X sounds as good as AIR or is ready for an MPC Live II.
