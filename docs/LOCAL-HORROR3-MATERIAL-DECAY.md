# CANITY 2.53 — native creature material decay (local candidate)

Compared with local baseline `94807d32`. No new ability, hitbox, UI, save field or unlock. The original v2.52 evolved sprite recipes and v2.51 parasite art are the identity reference; no third-party assets are embedded. Art is original, articulated Blender geometry, not a 2D paint-over. The low-sanity/architecture effects in other worktrees are not part of this result.

### What changes when threat rises?

I is exactly the accepted look. At II one particular material locally fails; at III the failure exposes the inside of the shell or a support; at IV the original outline/interaction cue survives but less of that original body is intact. Where a rolled edge should have air behind it the mesh has a real gap, not a painted black stripe.

|Family|II → III → IV / cue deliberately retained|
|---|---|
|Listener|A stitched membrane loosens → one ear-like recess widens into the torso → curled layers pull away from an empty cast. Its listening head is still recognizable.|
|Choir|A small reed valve splits → a row of hollow bellows softens across the chest → the waxy outer lips slump around multiple collapsing resonators. The low-set, broad head stays.|
|Needle|Neck cartilage starts chalking → old sheath cracks along one side → long flakes peel away from the upper spindle. Its unnaturally narrow tall neck remains legible.|
|Photophage|One cloudy lens → milky glass spreads across a bank and power cell → the cell body subsides under several dead lenses. The original live optics are not recolored.|
|Gleaner|Lichen takes the rim of its pan → rotten layers spread inward and to the hauling forearm → the corroded sloping bowl hangs amid crust on the torso. Its collecting arm remains the visual anchor.|
|Rummager|A breach in the felt → loose strips separate from the clothing → the hollow upper hood is seen through rotten folds. Grille and loot state remain meaningful.|
|Gatekeeper|Oxide on iron and fraying lining → plating opens over a failing inner vestment → shell layers and fabric collapse in different directions. The working amber lantern is independent.|
|Loom|Chitin lifts around waxy fibres → pale webbing bridges a larger abdominal fissure → split cavities reveal layers of old shed shell. The two raised warning legs still clear their old per-foot threshold.|
|Siphon|One ring dries → a gap opens between dehydrated annuli → asymmetric lips and sloughed casing break up its caterpillar body. It is still a low tethered creature, not a new codex species.|
|Latch|Wood swells at an edge → dark splits and a chipped knot interrupt the lid → planks and hanging splinters open real negative space around the jaw. Its open mouth is not a new interaction cue.|

### Reproduction & evidence

- Same native geometry path for software and GPU Combine: 40 actors, 40 animation-channel sets unchanged; 10 base meshes and plates byte-identical, 30 advanced meshes and plates changed. Base Blender scenes retained byte-for-byte. Native resource 253 SHA-256: `dd3b3b5ded3ee9978fb233ecf307a83ff9eb6d4f098add51c6f60f5eb404e025`.
- Run `python tools/qualification/check_metamorph_assets.py --baseline 94807d32`. Build instructions in `ArtSource/README.md`. Bake dossier from resource 253 after generating it.
- `test_volume_gallery.c`: 80 actual 400×400 lit actor frames (40 per renderer). The 20 I-stage captures are also byte-identical to the baseline, all other 60 differ; no postprocess added for comparison. `test_classic_dossier_native.c`: all 36 known selectable portraits match. Siphon has no legacy codex entry. `test_renewal_creatures_native.c`: 233/233; four tiers' left/right raised feet +0.138/0.138, +0.139/0.140, +0.138/0.139, +0.137/0.138 world units (original criterion >0.12).
- `tests/test_monster_decay_lighting_native.c`: compile in place of render.c with test_volume_gallery's same wrap flags and independently compiled game resource object. Start a fresh normal game in a test-only directory containing `depth-test` (not the user's data); set `CANITY_DEPTH_MODE=combine`. It checks the actual hardware disposition, real lamp-off setting, then software; records 30 per renderer at longer distance. Both baseline and candidate ran (120 dark comparison frames). No creative exposure lift. With the torch off fine surface detail is intentionally *not* legible at these distances; shape, gaps and active signals do more work. Review with the torch on too.
- Local evidence: `work/art-renewal/comparisons/{00-Listener…09-Latch}.jpg` (old/new GPU + new CPU), `all-variants-1.jpg` / `-2.jpg`, and `lamps-off-1.png` / `-2.png`. Source captures in `work/depth-test-decay/{baseline,candidate}`. These are scripted native rendering and rules fixtures, not human play or web/driver compatibility acceptance.
- 1280×720, 3 simultaneous tier-IV hunters, WCG66 (RTX 4060 Laptop): two 60-frame samples per build/backend in A-B-B-A order, 6 warmup frames per scene, measure render including native readback. Mean of each run's **median** / **p95**: CPU 29.97/38.59 ms → 32.19/39.17 ms; Combine 4.54/5.65 ms → 4.83/5.74 ms. Lights off CPU 23.11/29.00 → 21.68/28.75; Combine 4.44/5.45 → 4.45/5.48. Frame timings fluctuated even in the unchanged empty maze; additional close-range geometry has a cost, not an improvement to advertise. Not full-game FPS, worst-case crowds, or whole-campaign performance.
