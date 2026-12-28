# 2.57 local follow-up: live modal and environmental sound audit

Baseline: 2f7de85cfa484d036a7ff3bae1ff4ac354473ba5. No save-format changes.

In a sector the supplies overlay and lock consume input, not simulation time. Idle stamina, floor/run clocks, battery/vitals, cooldowns, world objects, throwables and hunters use real play ticks. The shop closes if the player is no longer hidden; hiding still legitimately protects against ordinary listeners. Escape pause/full route map remain distinct. The separate calibration minigame is unchanged. In the transfer cabin the sector clocks/events advance; cabin-local actors and contact are owned by the station simulation, not an attack at the sector coordinates left behind.

- **Mine sound well:** explicit walkable-path 28-cell reach, immediate pulse plus 2.2-second repeats during its 45 seconds. A sealed room is not an audible shortcut. Old code used the generic footstep-style attenuation threshold, so the advertised outer band was inaudible.
- **Pipe / wind-up clock:** the 18-cell resonant cue comes from the device, not the player. The clock remains silent to hunters until its 4-second timer expires.
- **Fire alarm:** start plus pulses at 2, 4, 6 and 8 seconds; the cooldown and two-use cap are unchanged. Previously only the first instant emitted anything despite a 10-second active indication. Phase is derived from the saved remaining timer.
- **F8:** 25-second remote speaker, initial pulse followed by repeat acoustic events and corresponding audio; audible reach 30 reachable cells. The signal stays on the speaker when the operator leaves.
- A steam valve, rolling cart, pushed shelf, shutter, generator, iron chain, glass, puddle and disturbed membrane produce ordinary local evidence. A tossed stone striking the pipe uses the same resonant source as tapping the pipe. Light switches, breakers, curtain, service hatches/cabinets and ventilation are not relabelled as guaranteed long-distance lures. The F7 heart expiration still emits its ordinary, audible scream.

**Acceptance (Windows native, isolated profile):**
- tests/test_realtime_fixtures_native.c: 120 checks. Production Update, input-to-shop, playable lock, actual listener moving/taking a target, contact damage in UI, finite-range and partition negative controls. Device interactions are staged at controlled poses, not a subjective playtest. Counter controls, flash and stamina timing share production code. The new test is registered in tools/build_validate.py.
- Existing 2.57 airlock routes: 227 passed. Existing 2.56 RC4 environment (eight floors, fixtures, saves, navigation) gate: 393 passed, 0 failed.
- Those counts cover this workstream, not the integrated six-workstream full suite, visual review, Web runtime or human balancing.
## Integrated 2.58 regression follow-up

The existing hunter event oracle encoded the older 22-cell base range / 15 strength threshold, conflicting with the requested 28 / 12 tuning. It now verifies both rulesets against numerical reach and path-cost criteria, all four threat tiers and all three listeners, wealth scaling, plus fully separated parallel corridors. The test requires new reachable acquisitions without allowing any disconnected-wall destination. It still runs actual monster updates and requires prior pursuit to clear correctly in safety.

Resonant fixture emission now uses the same world noise meter, hearing modifiers and acoustic dampener as ordinary operation sounds, without issuing a duplicate generic event. RC3 E-operated pipe and valve assertions verify both the original HUD attenuation and the actual acoustic strength (with separate resonant pipe versus valve source kinds). On baseline integration a147d22 with these two recompiled game translation units: events 28,506, RC3 664, realtime 120 and six dossier phases 89 checks passed. No save data or shared workspace was edited.
