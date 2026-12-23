# Local Horror2: what the monsters can actually know

**Baseline:** a6606fc, WCG66. Scope: hearing hunters, light hunter and exit warden. This is not a new enemy difficulty, released package or human playthrough.

## Source of the rules

Compare `v2.5.0:docs/RELEASE-v2.5.0.md`, `v2.5.2:docs/V5_设计与交接_20261109.md`, and the historical decisions `b31b911` (acoustic evidence rather than omniscient investigations) and `a2d655f` (one hearing budget for all three). Use the shipped 2.5.3 role multipliers and four threat-tier values, not obsolete tuning examples. Both hunter sight constants stay zero. The second hunter still moves more slowly; the third retains its lesser hearing and longer pursuit. The optional advanced listening and highest-tier delayed relay are still gated.

## What changes in play

- During a chase, successive audible footsteps update the actual last heard location. Stop making sound and the hunter finishes investigating that location, searches the reachable area nearby, then resumes patrol. Stale events cannot rekindle a chase and different hunters may each hear the same event.
- A strong decoy can redirect pursuit; a subsequent weak unrelated step does not immediately cancel it. Both require a connected acoustic path. A sealed room is not audible evidence; an open dogleg may be. Movement revalidates the next waypoint and swept body position as doors change, and does not use the player's position to escape a blocked path.
- A fourth-tier relay passes the original report, even if the sender hears a new noise before the relay fires. Save data uses existing evolution and actor fields; no change to save format. Locker and safe-zone protection, training exceptions and real contact checks are separate from sound detection.
- The exit warden steers toward its last genuinely heard/seen position, not a hidden player updated every frame. The photophage chooses the nearest visible thrown light when there is no visible player-held light. Smoke and walls matter. Specialized ambush, theft, spider and skill mechanics are not replaced with generic player tracking.

## Reproducible verification

`tests/test_hunter_perception_native.c` links the real production simulation; the old production objects pass **69/118**, the changed objects pass **118/118** with the same final assertions. Cases include multiple hunters, decoy versus footsteps, silence, locker, closed/reopened doors and a narrow alternate route, the delayed report racing a new footstep, training, switching tier and selection of competing lamps. The stricter search test compares two different silent player positions against the same recorded sound.

A second invocation of the same runner with `--save-roundtrip` and an isolated empty save directory passed **7/7**, using StartGame → acoustic event → SaveGame → LoadSettings → ContinueRun. `tools/build_validate.py` drives both cases. Selected production domain runs: actors **523**, evolution **52**, warden **105**, world **784**, rooms **665**, update **923** checks, all passed. No private player save, frontend input or live game-audio audition; spontaneous generated-level encounter feel and pacing still need manual play.
