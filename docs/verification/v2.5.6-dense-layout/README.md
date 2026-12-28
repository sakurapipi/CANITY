# Dense wall niches and safe anomaly topology (implementation-only)

Base: `12a8610455c4227a18b5e15c657bfea3ac7733f2` (production
`f1eb6f37d3188f22bc23df882960a5f1f57d5178`).

The requested change is a higher density of genuinely recessed objects and
clearer corridor floors, not a larger empty maze or an increase in loot.
Map marker 258 is selected only by accepted new normal/endless entries.
Historical 0/256/257 layouts retain their generation and restoration rules.
The 257 geometry and 258 geometry share an explicit, closed version predicate;
the save gate must accept 258 only under 256 gameplay rules. Future version
259 and unknown higher values still require rejection.

## Implementation
- Prioritise all eligible non-bed hide cabinets, the main breaker and all
  ordinary crates for real blind wall niches. Existing empty dead ends count
  as a valid niche, followed by excavation of one full tile only when there
  is exactly one open mouth and three solid walls. No room boundary or
  originally open passage may be removed. Every excavation uses the existing
  full-grid connectedness/dead-end budget; failure rolls the tile back.
- Pick local reachable slots, preserve content/lock/slot identity and avoid
  original spawn/exit, nearby objects, actors and authored room areas.
  Required fuses use a smaller relocation radius than optional loot, further
  bounded by the existing maze route from their assigned region. Preserve
  theme vaults, mimic shell/host identity, event caches, and key scene
  landmarks/controls. Medical beds and failed niches prefer wider side bays;
  a legal object remains at its previous point if no better placement exists.
- Fixed utility fixtures (switches, valves, pipes, stationary cupboards,
  generators, wall-mounted passive fixtures) try available niches first.
  Their cardinal facing/approach uses the same `SpatialAlcoveGeometryAt`
  contract as hide/box/now breaker anchors. A fixed wall-adjacent fallback
  stays within player-body clearance; mobile carts/shelves, transverse rails
  and floor hazards retain their distinct operational function and favor side
  areas where appropriate. Existing hard shutter/shelf bypass checks remain.
- The generation-only `Env256BuildGeneratedFloor` can excavate fixture niches.
  The restore `Env256BuildFloor` cannot modify the map. 258 restores the saved
  fixture set by the existing typed position/direction/state slots rather than
  relying on rediscovery of a fixture under the resumed player position.
  The save envelope and number of reserved words are not changed.
- On newly generated endless fractured-space floors, up to three real
  cross-wall shortcuts join already-open areas whose old walk route was at
  least eight cells, preserving original paths and avoiding authored rooms.
  On living-wall floors, up to two safe bent side passages are attempted;
  if the lattice has no eligible bend, a single-mouth pocket is attempted.
  The existing optional-material budget and space-gate behavior are retained.
  When a safe candidate cannot be found, leave the map unchanged instead of
  forcing a disconnected room or overshooting the dead-end budget. All terrain
  modifications precede resource and actor placement.

## Verification status
Implementation only: no executable, compiler, game, regression, performance
or seed sweep was run in this round, at the user's explicit direction.
No achieved density, latency or human playthrough claim is made.

The existing paired 257 test remains unchanged. The source for the true-entry
test now expects 258 from normal/endless new entries and contains unrun
Continue checks for saved fixture points and orientation and historical
257/256 layout restoration. After the user authorizes validation, compare
paired same-seed 257/258 floors with eligible/total box and hide niche
denominators, fixture niche count, gameplay reachability through all actual
barriers, zero unauthorized removed paths, room integrity, old/new cold
Continue and next-floor generation. Check live 258 endless living-wall and
fracture combinations independently and report safe-generation fallbacks.
