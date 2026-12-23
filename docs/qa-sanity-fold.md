# Sanity presentation: native CPU and D3D11

## Source and behaviour

The v2.5.3 `PerceptionEvaluate` / `PerceptionUpdate` smooth stress from the sanity fraction; the instant Sanity FX off override was already present. The v2.4.6 reference post contains four-neighbour blur, blood tone, grain, and horizontal wobble. The native 4b5ef35 change vectorized the same filtered result. In v2.5.3 the wobble was disabled in mouse-pitch mode, so the standard view could become red and soft while the hallway mostly held its shape. That was the perceptual gap; no difficulty or sanity-change rates were changed.

Both CPU and Combine render the scene into the same world buffer before the HUD. On High, a pair of slow, asymmetric image creases now bends the outer corridor back on itself; highlights from the actual world produce doubled edges and colour-separated reflections. Medium reduces the new response; Low and Minimal retain their old scene. The same committed world geometry, actual view ray, interaction, sight checks and collision continue underneath. The historic Madness room鈥檚 forced perceived ratio is intentionally unchanged. Old character hit flash and the game鈥檚 separate low-sanity lighting curve are not part of this repair. No new flashes, overlay, gameplay colour or audio cue.

## Reproduction

Run on native Windows:

    python tools/verify_perception_fold.py --before <clean-94807d32-worktree> --jobs 4

Both processes load the actual executable resources. The CPU run must report route 0/0, Combine must reach 2/4; a warm-up or fallback never counts. No visible window, cursor capture, real player profile, save edit, AI turn or camera input. The fixture uses an actual generated room, a frozen camera, a working flashlight and an ordinary HUD with an action caption. For each ratio it samples the same five phases over 0.8 seconds, comparing low sanity to **the same low-sanity frame of the old build**, not to a clean image. Only the existing effect state is initialized to its settled value to make each A/B reproducible. The 100% comparison includes the entire composed HUD; at all six levels it compares every central interaction-region pixel and actual caption glyph mask. After the 5% run it toggles Sanity FX off, checking immediate equality against a calm render, then compares reduced modes to the parent.

The paired native runs are repeated in reverse order for frame-cost inspection. Times measure Render3D and not display scanout, the test map is not a game playthrough, and concurrent build/GPU workloads can move tail percentiles. Detailed measurements and readback contact sheet live under `work/sanity-fold/`, generated on demand.


## WCG66 result (renderer 94807d32 before / b17ccf32b3 after)

Confirmed genuine 1280×720 CPU and D3D11 RTX 4060 routes in each fresh process. 100%, 60%, 45%, 30%, 15%, 5% respectively: mean absolute channel change over both outer fifths across five matched instants was **0 / 0.09 / 0.39 / 1.47 / 5.65 / 8.47** on CPU and **0 / 0.11 / 0.56 / 2.92 / 8.29 / 12.49** on Combine (8-bit RGB). This measures the *additional* effect over the already grained/blood-tinted 2.53 image. All 60 matched views had zero difference over the central interaction patch. At each ratio both routes also preserved the real caption's foreground mask exactly. Calm fully composed screens, immediate-off frames and Low/Minimal visual output match the baseline byte-for-byte. The map fingerprint and true camera stayed unchanged.

At 5% sanity in this A/B: Combine old/new p50 **5.87 / 5.99 ms**, p95 **6.80 / 6.88 ms**; CPU **19.83 / 23.61 ms** and **27.71 / 37.05 ms**. CPU frame timings varied even at 100%, where the output and active code fast path were unchanged (**13.46 / 17.61 ms**, p50); that run alone cannot isolate all 3.78 ms to the new effect. Do not turn these results into an FPS promise. The focused native V5 perception/rules and original architecture/coupling gates also passed without changing baselines. The visual result is a curved, doubled peripheral corridor and objects, not a shifted central aim or a heavier fullscreen tint.
