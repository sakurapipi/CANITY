# CANITY RC6 fixture placement and render geometry verification

## Defect and scope

Previous native renderer ignored the container/hiding spatial anchor's actual
support and mount height. A crate in a 1.50m high rack was rendered at floor
level. The wall-inset label also rendered the old standalone shelter, and
the isolation curtain and roll shutter always lay along world X, even when
a procedural corridor needs a world-Y upright panel. Web classic used original
baked floor sprites and circular cues, without the directional barrier models.

The repaired renderer consumes the world team's actual one-ended cell recess
(`SpatialAnchor.recess`, yaw, position/height and approach), not a fake curved
wall. It builds a mouth frame, internal edge, back panel and true supports
inside that cell. Elevated cases attach to a support deck; niche supports meet
the backing panel. Existing standalone/half-inset covers keep their original
theme-specific detailed silhouettes and are not relocated by presentation code.
Both native backends consume the same shared geometry. The classic renderer
projects the same new fixture boxes against its production per-column wall
depth and orders them among the normal actor/sprite queue.

The shared vertical panel axis is supplied by world: closed curtain/shutter
span the horizontal rail, while open fabric gathers at one jamb and an open
shutter rests above the passage. No collision, save format, map gen, forced
movement, balance or AI changes are made by this render work.

## Real generated floor captures

Production baseline object cache verified against 7885b585. Candidate: world
2899c9e + e55179e, with rendering 6006fbd + 250e225. The new local visual probe
ran isolated normal StartGame and actual GenerateLevel, not mocked environment
records or a test-only plan. All six scene classes observed for the CPU and
hardware GPU Combine routes independently, at 1280x720 on seed 31 F1-F2:

| Scene | Result |
|---|---|
| genuinely wall-mounted chest | F1 slot 1 (28.50,8.44), yaw 90, mount 4 at 1.00m |
| elevated chest | F1 slot 3 (9.50,33.50), mount 5 at 1.50m; old screen showed at floor |
| truly recessed cover | F1 slot 0 (26.50,14.44), yaw 90 and approach (26.50,15.80) |
| standalone cover | F1 slot 3 (17.50,7.50), original cylindrical themed silhouette retained |
| isolation curtain | F1 (2.50,19.50), actual rail Y axis; old view at this generation site only showed a thin edge; new open/closed states visible |
| roll shutter | F2 (13.50,12.50), rail X; real interaction transitions open to closed |

Native CPU reported route 0; Combine was actual hardware route 2. All six
classes were seen on both, not simulated graphics flags. Old and new sequences
use the same deterministic generation inputs, but some anchor slots differ
because actual placement is intentionally upgraded; these contact sheets
are not a claim of pixel equality or exact camera equality across old/new
map generation. The oblique photos demonstrate recessed support/cover at new
world anchor, including the two backend material appearances.

- [Generated anchors: baseline, actual CPU, actual Combine](fixture-layout-evidence/anchors.jpg)
- [Curtain and shutter open/closed: baseline, CPU, Combine](fixture-layout-evidence/barriers.jpg)
- [Oblique view: real recessed frames/back/support](fixture-layout-evidence/niches-depth.jpg)
- [CPU receipt](fixture-layout-evidence/native-cpu.txt)
- [Hardware Combine receipt](fixture-layout-evidence/native-combine.txt)

Additionally, the shared geometry specialization test exercised all 12
container styles open/closed, all eight cover archetype configurations,
both cardinal axes of each barrier, each open/closed state, roof bounds and
one-cell recess bounds. 555 shape operations and eight barrier combinations
passed. This specialized test checks all supported descriptions, not
individual visual art approval of every archetype on all platforms.

## Explicitly pending integration

This isolated render tree did not include the separate interaction team's
257 save acceptance changes. The visual receipt's attempted optional export
therefore correctly found no save from the old validator (old accepts
mapgen 0 and 256). This does not supersede the other team's fix: the fully
combined build must re-test real saving/restoring and produce new Web import
fixtures. No unsupported pass is assigned for disk save or browser screenshots
in this report.

Reproduce on the final integrated tree with its exact matching native object
cache:

    python tools/run_fixture_visual_native.py --export-saves

This runs the geometry and native screenshots with independent fresh profiles.
Then, once final Web WASM is built:

    python tools/run_fixture_visual_web.py --fixtures work/fixture-visual/cpu --dist web/dist

The Web script creates fresh independent contexts, imports each candidate
fixture, reloads, uses actual Continue and captures the live game canvas,
checks playing mode and records the WASM SHA and page exceptions. The
resulting scenes still require human-style visual inspection of the screenshots.
