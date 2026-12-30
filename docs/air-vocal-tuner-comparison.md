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
| Detection | Five named detection behaviours | Five selectable profile starting points plus a continuous Detection fine-adjustment knob; profile names are references only, not claims about AIR internals |
| Voice range | Five named ranges | Five matching choices exposed with provisional analysis windows: 60–180, 60–300, 80–500, 120–800 and 180–1200 Hz; these are not AIR's internal thresholds and need vocal validation |
| Key / scale | Broad scale list including modes, pentatonic and triads | Chromatic, major/minor, harmonic/melodic minor, five church modes, major pentatonic, major/minor triads, root-only and custom 12-note masks implemented; verify in MPC UI |
| Retune | 1–1000 ms | Speed is a percentage mapped to provisional mode-specific one-pole time constants, not an AIR-equivalent Retune Time. Musical: 220→8 ms; Melodic: 120→2 ms; Hard Tune: 45→0.5 ms from Speed 0→100. A one-pole reaches about 90% in 2.3 time constants |
| Reference | 420–460 Hz | Reference tuning uses AIR’s documented 420–460 Hz range, with 440 Hz default, and is supported in quantization |
| Natural / robotic | Product claims discreet through robotic correction | Musical, Melodic and Hard Tune response paths exist, but audible differentiation needs real-voice testing |
| Formants | No dedicated formant control listed in the Vocal Tuner parameter table | Dedicated formant processing is not implemented |
| Vibrato | No dedicated vibrato control listed in the Vocal Tuner parameter table | A periodic 3–9 Hz residual-pitch detector feeds an independent Vibrato preservation control; synthetic tests only, not validated on recorded voices |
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
- Verify the expanded scale and five-range choices in the MPC host UI and validate their behaviour with recorded vocals.
- Define and document how Detection settings relate to AIR's five behaviours. Prefer named profiles over a vague percentage if that proves clearer in use.
- Treat the documented Speed curves as provisional; calibrate perceived note-settling time against AIR using the same real vocal transitions. Do not equate the internal one-pole time constant directly to AIR's Retune Time.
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
- Validate the implemented periodic vibrato detector and explicit preserve/reduce control on recorded voices; improve it if listening tests expose false detections.
- Humanize behaviour validated on real expressive vocals.
- Independent Tracking control with documented trade-offs.

## TUNE-X Detection profile starting points

The selector offers the same five labels shown in AIR's documented interface, but the values below are TUNE-X's own starting points for its existing YIN threshold and voiced-region confidence controls. They are **not reverse-engineered AIR settings** and do not imply algorithmic parity. The continuous Detection knob remains available for fine adjustment; moving it changes the profile selector to Custom.

| Profile label | TUNE-X Detection starting point |
|---|---:|
| Unworried | 65% |
| Default | 50% |
| Selective | 35% |
| Picky | 20% |
| Blind | 85% |

The profile values are deliberately provisional until they can be evaluated against recorded vocals. Each value drives both the YIN periodicity threshold (0.08–0.25) and the minimum voiced-region confidence (0.72–0.54). Higher values are more permissive in TUNE-X's current detector. The percentage is not a direct probability or a universal measure of pitch confidence. A synthetic noisy-voice regression now checks that Picky rejects a difficult noisy periodic signal while Blind accepts its 220 Hz fundamental; this is a narrow detector check, not a speech-quality or profile-equivalence test.

## Current Speed response curves

The current code uses logarithmic interpolation between these endpoints as Speed moves from 0% to 100%. Values below are internal smoothing time constants in milliseconds, not measured end-to-end note-settling times.

| Mode | Speed 0% | Speed 25% | Speed 50% | Speed 75% | Speed 100% |
|---|---:|---:|---:|---:|---:|
| Musical | 220 | 96.1 | 42.0 | 18.3 | 8 |
| Melodic | 120 | 43.1 | 15.5 | 5.6 | 2 |
| Hard Tune | 45 | 14.6 | 4.7 | 1.5 | 0.5 |

For a one-pole smoother, approximately 90% of a step response is reached after 2.3 time constants. The one-pole implementation is now regression-tested to reach the expected ~90% response after 2.3 time constants across different simulated host block durations. The actual vocal result also depends on analysis hop, note tracking, PSOLA scheduling and pitch-mark availability. These numbers must not be presented as AIR-compatible millisecond settings until the A/B protocol measures equivalent settling behaviour.

## Current decision

The current streaming PSOLA implementation is a research candidate, not a locked production algorithm. Keep it only if the real-vocal A/B demonstrates acceptable quality and ARM32 performance. If it fails, benchmark a hybrid PSOLA/transient path and a phase-vocoder alternative rather than weakening the acceptance tests.

**Release rule:** green CI, native/ARM builds and desktop host simulation are necessary integration checks, not evidence that TUNE-X sounds as good as AIR or is ready for an MPC Live II.
