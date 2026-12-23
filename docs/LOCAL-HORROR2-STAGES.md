# Local four-stage creature direction, based on a6606fc7

The starting identity of each creature is the actual 2.52 paper specimen translated
to 3D by the preceding local build. Keep that first stage; later a player should
recognize what the creature used to be. The reference is the historical
`v2.5.2:src/domain/sprites/sprite_evolved_models.c` (ChestCage, BlindHead,
Hunter, LightCreature, Spider, Collector, Scavenger, Warden and Mimic); the
segmented parasite is based on the older BakeMonsterParasite art. None of the
new shapes are screenshots or third-party real anatomy. No combat changes.

| Family | II: first deformation | III: twisted posture/open tissue | IV: collapse |
|---|---|---|---|
| Listener | One cheek opens into an ear; head turns toward it | Split ear, larger lobe and crooked jaw | Other cheek collapses; heavy mantle drags along one side |
| Choir | One throat bellows swells against a lowered shoulder | Second lobe and resonant opening spread across chest | Open bellows cavity and hanging folds; body crouches under the weight |
| Needle | Long supported neck starts to bow | Negative space opens between two tendons | Torn neck fin and hooked profile; head and reaching arm pull apart |
| Photophage | First lopsided hood and satellite eye | Multiple hollow cups displace the hood | Eyes overgrow the face and one shoulder; the dormant glow remains readable |
| Gleaner | Outer edge of the held dish starts to cup upwards | The arm and basin develop a mantle and folded lips | A secondary socket opens within the basin and the figure slumps toward it |
| Rummager | Shroud drops well below one shoulder | The robe separates into perforated, swinging folds, head turns | Face almost disappears in a collapsed cowl and low skewed mantle |
| Gatekeeper | One shoulder and half of the mantle sink under a swelling shroud | Broken helm and asymmetrical longer folds | Helmet opens into a hollow and its lower rim unfolds beside the lantern |
| Loom | One dorsal lobe lifts and a face vane emerges | Back separates into two uneven physical shells; tendon visible | Partial slats disappear completely, the split opens further and the cheek tears out |
| Siphon | One edge of the sucker flares, a dorsal fin lifts | Twisted belly and unilateral hood grow away from the segmented body | Offset secondary pit, half-unfurled lip and perforated fin; no fake spider legs |
| Latch | Raised jaw twists and soft lining spills beyond one corner | Lid splits into distinct left and right slats, and one support frays | Boards and a solid face section go missing, revealing air and an off-centre mouth |

The asset-only bind-space deformation acts on vertices **and existing joint
origins**. No joint is added or removed. Walk/attack targeting, bone animation,
hit detection, state markings, AI, discovered records and user progress are
not modified. Generate from the existing `ArtSource/Depth.py` then
`ArtSource/BakeDossier.py` workflow.

## Verification on WCG66

- Reopened 40 independent Blender source scenes while rebuilding the shared
  C3V1 mesh pack and CP01 dossier. The 10 stage-I C3V records and plates are
  byte-identical to a6606fc7, and the 10 original stage-I editable libraries
  remain untouched. All 30 later records and plates differ. All 40 joint-ID
  sets are preserved. Recheck with `tools/qualification/check_metamorph_assets.py`.
- Clean Windows C99 local-renewal build and final resource rebuild passed. The
  real native volume-gallery entry initializes the game and renders 10 × 4 on
  D3D11 Combine plus 10 × 4 on CPU in an isolated profile. At the identical
  camera/light/pose, all 20 stage-I image files on the two paths are byte-exact
  versus the previous build; all 60 later image files differ. Existing dossier
  native test matched 36 discovered-record images exactly (Siphon has no codex
  slot; its plate exists). Unknown-record UI was not modified.
- A separate three-angle uniformly normalized binary outline comparison,
  insensitive to lighting/colour and mere enlargement, gave mean 28.04%
  silhouette difference across 30 adjacent-stage pairs; lowest pair 12.43%
  (Latch I->II). These are geometry diagnostics, not player preference scores.
- This validates native still frames from game start and the known codex pixel
  path, not a second full campaign, animated pose survey, collision retuning
  or player perception study. Review the five-plus-five native sheets and each
  family's four-tier comparison at game scale. No upload or release.



## Integrated regression: Loom's web warning

The downward twist of the advanced breast shell had pulled joint 6 below its
support, making the lower side hard to read even with a fully raised foot.
The upper coxa now follows a socket in the hard thorax; the adjustment is
blended to zero before the knee. Only Loom II/III/IV are rebaked. The
attack timing, lower six legs, the stage-I geometry and test threshold are
unchanged. Same real rendered geometry, minimum Z rise in world units at
full warning, joints 2/6 (identical on all three difficulty settings):

| Stage | Before | After |
| --- | --- | --- |
| I | .138 / .138 | .138 / .138 |
| II | .134 / .125 | .139 / .140 |
| III | .129 / .110 | .138 / .139 |
| IV | .126 / .101 | .137 / .138 |

Native creature rules: 227/233 -> 233/233. The two 40-frame galleries and
the 36 codex plates were rerun against the corrected resource, not a cached
EXE. The test now prints the tier for every measurement.
