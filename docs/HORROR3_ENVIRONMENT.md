# CANITY: environmental architecture (local candidate)

The normal seven-room order is defined by RoomArchetypeGet, not by raw texture ID. Architecture follows that table for rooms and connecting halls. Story overrides take precedence. The visual layer does not register objects, open holes, move doors, cast gameplay sight rays, or write cell metadata. Existing closed-back wall damage and previous game-specific visibility, interaction and light checks remain.

| Normal floor | Room identity | Material | Environmental cues visible without hue |
|---|---|---|---|
| 1 | Resonance Well | 5, boiler | Retained old cast-iron pipes, service cables, damp floor and caged lights. Fixed-camera geometry and pixels match the baseline on each backend. |
| 2 | Debt Vault | 1, steel | Diagonal steel frames, louvred trays, punched chequer plate |
| 3 | Overload Beacon | 4, frost | Cold fins, angular ice teeth, fractured ice and slit lights |
| 4 | Vital Exchange | 3, ward | Recessed square panel lights, ceramic bump strips and inlaid linoleum |
| 5 | Swap Gate | 0, masonry | Corbels, stone vault ribs and staggered chipped pavers |
| 6 | Madness Covenant | 2, timber | Dark chair rails, coffer beams, blocked parquet and small sconces |
| 7 | Borrowed Heart | 6, organic | Asymmetric ribs that branch around the wall/ceiling joint; overlapping, irregular carapace seams |

Outside designated flooded cells, floor wet specularity belongs to the boiler rather than every floor. Modest family air tint/density is for high-sanity ordinary views; story, blood, fog and blackout events keep their overrides.

## Reproduction

On Windows with MinGW, the production D3D11 backend, Python 3 and Pillow:

    python tools/verify_environment_native.py --baseline PATH_TO_94807d32_WORKTREE --output PATH_TO_EVIDENCE
    python tools/environment_contact_sheet.py PATH_TO_EVIDENCE

The first command builds and links each native renderer separately, uses independent disposable profiles and never takes mouse or keyboard focus. It confirms that the active backend is the real software volume rasterizer or physical D3D11 volume route, not a silent presentation fallback. Optionally give --objects PATH_TO_MATCHING_BASELINE_OBJECTS only when the non-render modules are unchanged. The second command refuses mismatched layout proofs and makes eight full-color/gray comparison sheets. For each row the columns are: baseline hardware, candidate hardware, candidate software.

## Validation on WCG66

- Generated four deterministic normal floors per identity (28 layouts). Baseline/candidate grid and cell metadata hashes, reachable/walkable counts and dead ends match. From each identity, captured views at player height in both a real room and a generated hallway.
- Also captured two identical fixed architectural camera poses per identity. Total before/after: 112 native frames. Fixed comparisons use the *same* neutral air and lighting, so they cannot pass solely by changing fog color.
- Matched-pose grayscale crop checks (all 21 pairs, both viewpoints; 8-bit mean luminance difference after independent contrast normalization): D3D11 floor 16.55 to 32.54, ceiling 27.51 to 50.88, wall 29.05 to 47.31. These demonstrate measurable structural separation, not blind recognisability or a gameplay score.
- Fixture triangle count median 3,250 to 1,806, maximum unchanged at 3,588. On the shared test machine, fixed-pose median hardware pass time was 0.61 ms before / 0.65 ms after. These are isolated 640x400 raster passes, not FPS or whole-game performance. CPU-only images were also checked; concurrent machine load rules out claiming its faster time as an end-to-end improvement.
- Full color/gray sheets keep the actual dark exposure, without increasing room lighting to manufacture contrast. Steel and frost can both read cool at a distance, but diagonals and louvres versus vertical fins and angular ice separate them. Organic ribs and timber coffers remain intentionally dark; room landmarks, controls, saves, AI and narrative are outside this art-only fixture and should also run through combined acceptance.
