# CANITY 2.53 local monster art: test notes

**Scope:** model/portrait continuity only. No combat numbers, save schema, camera,
level generation or spawning changes, and no upload. Not an overall game acceptance test.

| Evidence | What it proves | What it does not prove |
|---|---|---|
| Actual older sprite plate contact sheet from the v2.5.2 drawing code (matching blob b12c4cb0fcc9d3627fa260c50be30e1f54069b40; fallback resource not linked) | The historical proportions, styling, equipment side and tier identity were inspected from rendered art, not release summaries | Sprite facing is not a reference for every 3D view |
| Blender 4.5.17 library generation + individual scene open/save | All 40 jointly editable articulated scenes and one native C3V mesh library were built | Does not prove in-game animation on its own |
| Windows original gallery entry; 40 models × two backends (D3D11 and software), 400×400, same isolated fixture, real renderer and resources | Models load, draw and yield 40 distinct stills per path | Not a ten-encounter player route, GPU timing comparison or complete animation proof |
| Dossier pixel gate, 9 accessible forms × 4 stages | Existing native codex selection returns the matching 3D-derived plate, alpha/colour pixels and bounds are identical to the shipped asset | Siphon has no current codex slot. A silhouette preview is not an encounter or acquired research |
| Full native compile/link | The checked-in mesh and portraits are Windows build inputs; changes invalidate cached resources | Not a human test of fear, confusion or difficulty |

**Judgment:** retain the local archive framing and limited palette. The three
hunter silhouettes, exposed chest stages, Gleaner's lateral dish, Gatekeeper's
lamp and worm's radial sucker are intentionally informative even without colour.
The closest tier pair remains I/II: small cracks and cables should be less
obvious than the transition to broken armour at III. Validate III/IV survival
readability in the current combined product's lighting, not just against the
dossier background.
