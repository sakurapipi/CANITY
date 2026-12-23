# Sanity score: Windows playback receipt

**What changed.** Normal exploration and pursuit now share the *actual menu recording* when sanity is at least 60% of the player's current maximum. Below 60%, a newly written syncopated stereo passage takes its place; below 30%, switch to a different low-register triplet passage with a softly rising narrow-band ring. Returning to exactly 30%/60% restores the correct upper band after 240 ms stability. Brief crossings do not retrigger music. The two new phrases and their delayed, spatially separated accents are synthesized from notes rather than sampled from other games. For the use of space around important sound cues, an artistic reference was [Frictional Games’ SOMA: Behind the Sound](https://frictionalgames.com/2015-09-soma-behind-the-sound/).

**Before.** At revision 94807d32, on WCG66 an actual released Windows process played the menu through its own audio endpoint (process-isolated loopback RMS ~0.106, both CPU and Combine). On a non-input desktop a continued game auto-paused, so its silence does *not* prove active gameplay was silent. A controlled active-run comparison using the prior music objects and bundled files produced RMS 0.106; it matched the old exploration recording rather than the menu recording. The claim that all running copies or all output devices were silent could not be reproduced. No user profile or system volume was changed.

**After.** For a Windows local candidate compiled with CANITY_LOCAL_RENEWAL:

```
python tools/qa_score_receipt.py path/to/canity.exe --music path/to/music
```

The executable uses two throwaway profiles, normal new game/continue, the same frame director as CPU/Combine, and the final stereo PCM mixer before device submission. It does not open a foreground window, use a microphone or write player saves. One run includes only score; the other adds a real left-side hunter step and a centered UI pickup over the identical 5% passage. Assertions measure the *audio difference*, not the HUD or selected tier.

| Sanity | 100% | 60% | 59% | 30% | 29% | 5% |
|---|---:|---:|---:|---:|---:|---:|
| PCM RMS, music volume 80% | .0938 | .0683 | .0419 | .0448 | .0555 | .0596 |

Independent decoded-file alignment matched the menu at 100%/60% and the original chart recording during calibration (normalized correlation 1.000 in all three). Ring-band RMS ~.00014 at 29%, ~.0038 at 5%, and ~.000002 on recovery to 30%. Both paused and muted score reached exact digital zero. At 5% the left-side monster's isolated RMS was 1002/0 (L/R, 16-bit units), and the centered UI cue's was 1265/1265. Other checks: save/continue at low sanity, return to menu, no-file procedural fallback, non-100 maximum, threshold flutter, native compilation, and WebAssembly build. Numeric program audio is not a headphone listening session or proof of a particular system mixer/driver route.
