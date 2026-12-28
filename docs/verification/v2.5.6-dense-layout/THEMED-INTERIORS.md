# Seven interior item material families (production source only)

Dependency: dense-layout generation 187dd78; shared rendered recess b5d80b75;
themed outer niche 3f6d8473. This patch is limited to interior crates, safes,
hide cabinets, surfaces and support fittings. No new physical cell, collider,
container/hide identity, loot or lock rules are introduced.

Both native volume rendering and classic/Web consume the same emitted shape
descriptions. The material is derived from the actual map-cell theme (not
container class alone), so a medical kit or safe can still match its floor:
- 0 Fortress: masonry corbels, stepped stone coffer/iron straps and stone
  alcove with a visible dark door opening.
- 1 Storage: bent-sheet shelves, rail perforations/pressed case corners,
  paired tall badge/vented lockers.
- 2 Madness: dark carved cabinet mouldings, worn brass, irregular inset
  framed mural leaves.
- 3 Ward: smooth enameled trays, raised rim, gasket, frosted observation
  window and quiet medical emblem. The under-bed design keeps its original
  floor clearance and is not falsely recessed.
- 4 Power: rail-mounted insulating pads and bus/vent construction, vertically
  divided service cabinet with an inset instrument.
- 5 Mine: split-plank shelf, iron angles, oxidized reinforcement and heavy
  maintenance cabinet with distinct crosspieces.
- 6 Flesh: narrowed stepped organic pod profile, ligament support and
  contracting side petals/folds, with a stable upright axis and a hollow
  opening on the damaged side.

Open forms display an empty recess: doors move visibly into a lateral leaf,
desk drawers extend their tray, stone lids slide, pods retract their side
membrane, and portable cases lift their lid. Searched crates retain the same
identity. Locked/available lamp behavior remains the existing state-dependent
indicator. Supports and ornaments are behind the mouth; distant geometry
retains the large theme construction while fine close-range details are
limited. Marker 257 and standalone objects preserve historical visual forms.

The existing shared geometry contract source was adapted to its extended
arguments without changing legacy assertions, and an **unrun** new matrix
was written for actual seven materials, all twelve container classes,
open/closed, close/far, seven recessed concealment families, geometry-based
(non-palette) safe distinctions and the 72-box Classic budget. No compiler,
test, game, screenshot, subjective appearance or performance verification
was performed this round, at the user's instruction.
