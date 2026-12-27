# Rhythm calibration startup-only timing, Windows isolated native verification

The user-reported startup is the interval from accepting Q/W/E/R on the prepared calibration prompt to the existing chart's first track seek. Two intentional non-playing waits were in series: READY 1.25 seconds, then chart-entry 2.40 seconds. Both are reduced by half (0.625 and 1.20 seconds). Total configured wait: 3.65 → 1.825 seconds. The separate device latency compensation, chart, original track, seek sample, note windows, approach/acceleration formula, 40-second gameplay duration, and key bindings are unchanged.

Evidence from the same narrow native production-link harness with fixed host focus, a modeled ready audio provider and 60 ms output latency. Both original and modified production calibration translation units were linked separately against the same isolated game objects, and driven from the actual hiding and recovery-station entry paths:

| Measure | Original | Updated |
|---|---:|---:|
| READY | 1.2500 s | 0.6292 s |
| Silent chart-entry | 2.4000 s | 1.2000 s |
| Start press → audio seek | 3.6500 s | 1.8292 s |
| Playback clock through completion (includes modeled latency and unchanged 6 ms allowance) | 40.0667 s | 40.0667 s |
| Successful judgments in same controlled score route | 57 | 57 |

The 0.0042-second discrepancy from configured half is one 240-Hz tick; no post-start time scaling occurs. Actual start and end, initial audio compensation and original seek location, 4/20/36-second scroll acceleration checks and both dispatch paths passed: original 1786/1786 and updated 912/912. The difference in assertion counts is because the updated non-playing wait takes fewer fixed steps. No track was played or regenerated as part of the harness. This is audio-scheduling and score-logic validation, not a headphone perceptual judgement. The new regression is included in the ordinary build validation runner.
