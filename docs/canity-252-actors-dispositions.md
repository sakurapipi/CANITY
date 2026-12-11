# CANITY 2.5.2: actor and tool dispositions

Snapshot: `9dbc438` (official v2.5.1 base plus the original local 2.5.2 changes).
The original worktree, game saves and release files were not modified by this lane.

## Scope and evidence

The report covers exactly the 78 distinct actor/tool rows in the frozen ledger. “Baseline change, source matched” does not mean a per-ID replay or interactive Windows certification. It means the audited production branch of the failure is addressed in the original user snapshot; retain case-by-case native or interactive checks for high-risk behaviors. A14 shares the same ledger cause as E09 and must be counted once globally.

| ID | Disposition |
|---|---|
| A01 | Baseline change also confirmed by isolated native replay |
| A02 | Baseline change also confirmed by isolated native replay |
| A03 | Baseline change also confirmed by isolated native replay |
| A04 | Baseline change also confirmed by isolated native replay |
| A05 | Baseline change also confirmed by isolated native replay |
| A06 | Baseline change also confirmed by isolated native replay |
| A07 | Baseline change also confirmed by isolated native replay |
| A08 | Baseline change also confirmed by isolated native replay |
| A09 | Baseline change also confirmed by isolated native replay |
| A10 | Baseline change also confirmed by isolated native replay |
| A11 | Baseline change also confirmed by isolated native replay |
| A12 | Baseline change also confirmed by isolated native replay |
| A13 | Baseline change also confirmed by isolated native replay |
| A14 | New patch: original probe and focused native regressions, including cold save/continue; count once globally with E09 |
| A15 | Baseline change also confirmed by isolated native replay |
| A16 | New patch: focused native regression |
| A17 | Baseline change also confirmed by isolated native replay |
| A19 | Baseline change also confirmed by isolated native replay |
| A21 | Baseline change also confirmed by isolated native replay |
| A22 | Baseline change also confirmed by isolated native replay |
| A23 | Baseline change also confirmed by isolated native replay |
| A24 | Baseline change also confirmed by isolated native replay |
| A25 | Baseline change also confirmed by isolated native replay |
| A26 | Baseline change also confirmed by isolated native replay |
| A27 | Baseline change also confirmed by isolated native replay |
| A28 | Baseline change also confirmed by isolated native replay |
| A29 | Baseline change also confirmed by isolated native replay |
| A30 | Baseline change also confirmed by isolated native replay |
| A31 | Baseline change also confirmed by isolated native replay |
| A32 | New patch: focused native regression |
| A33 | New patch: native text assertions or source review (see below) |
| A34 | Baseline change also confirmed by isolated native replay |
| A35 | Baseline change also confirmed by isolated native replay |
| A36 | Baseline restored three bands; new patch preserves 9-tile mid threshold, tests 12/13 and aligns documentation |
| A38 | Baseline change also confirmed by isolated native replay |
| A39 | Baseline change also confirmed by isolated native replay |
| A41 | Baseline change also confirmed by isolated native replay |
| A42 | Baseline change also confirmed by isolated native replay |
| A43 | Baseline change also confirmed by isolated native replay |
| A44 | Baseline change also confirmed by isolated native replay |
| A46 | Baseline change also confirmed by isolated native replay |
| A47 | Baseline change also confirmed by isolated native replay |
| A48 | Baseline change also confirmed by isolated native replay |
| A49 | Baseline change also confirmed by isolated native replay |
| A50 | New patch: focused native regression |
| A51 | Baseline change also confirmed by isolated native replay |
| A52 | Baseline change also confirmed by isolated native replay |
| A53 | Baseline change also confirmed by isolated native replay |
| A55 | Baseline change found; no completed directly comparable replay |
| A56 | Baseline change found; no completed directly comparable replay |
| A57 | Baseline change also confirmed by isolated native replay |
| A58 | Baseline change also confirmed by isolated native replay |
| A59 | Baseline change found; no completed directly comparable replay |
| A60 | Baseline change found; no completed directly comparable replay |
| A61 | Baseline change found; no completed directly comparable replay |
| A62 | Baseline change also confirmed by isolated native replay |
| A63 | New patch: native text assertions or source review (see below) |
| A64 | Baseline change found; no completed directly comparable replay |
| A65 | Baseline change found; no completed directly comparable replay |
| A66 | Baseline change also confirmed by isolated native replay |
| A67 | Baseline change found; no completed directly comparable replay |
| A68 | Baseline change found; no completed directly comparable replay |
| A70 | New patch: focused native regression |
| A71 | Baseline change also confirmed by isolated native replay |
| A72 | New patch: native text assertions or source review (see below) |
| A73 | Baseline change also confirmed by isolated native replay |
| A74 | Baseline change also confirmed by isolated native replay |
| A75 | Baseline change found; no completed directly comparable replay |
| A76 | Baseline change also confirmed by isolated native replay |
| A77 | New patch: focused native regression |
| A78 | Baseline change found; no completed directly comparable replay |
| A79 | Baseline change found; no completed directly comparable replay |
| A80 | Baseline change found; no completed directly comparable replay |
| A81 | Baseline change found; no completed directly comparable replay |
| A82 | Baseline change found; no completed directly comparable replay |
| A83 | New patch: native text assertions or source review (see below) |
| A84 | Baseline change found; no completed directly comparable replay |
| A85 | Baseline change found; no completed directly comparable replay |

## Baseline source evidence

- **A01–A08:** src/loop_wrench.c, src/mimic.c, src/loop_items.c: blocked reach and push, true facing, respect existing stun, replacement smoke.
- **A09–A12:** src/loop_frame.c, src/domain/throwing/flare_heal.c: projectile wall checks, actual credited HP, one mimic hit, playable cooldown scope.
- **A13/A21–A24/A26–A27:** src/money.c uses same nearest LOS filter for HUD/pickup, ACT_INTERACT and source-scoped cleanup.
- **A15/A17/A19:** src/entity.c no longer clears unrelated stuns, filters player/light with smoke, records light beast catches.
- **A25/A76:** src/domain/throwing/shot_impact.c counts newly explored cells, src/game.c includes second light beast and spider in sonar.
- **A28–A31:** mimic hide timer is separate from chase, symmetric grid LOS, collector calls LOS, phase beacon clears with other throwables.
- **A34–A36/A38:** threat_telegraph.c filters visible candidates before selecting, ticks cooldown while visible, exposes far band; smoke uses PointInSmoke.
- **A39/A41–A44:** decoy priority and phase instructions corrected; character runtime applies acoustic scale and exposes light afterimage; mimic attack calls guard bonus.
- **A46–A49:** src/entity.c de-duplicates knockback and does not score forced retreat as wrench action; separately expires Hunter slow; detection distinguishes target.
- **A51–A53:** src/entity.c checks occupied candidate tiles, resets spawned hearing state, and exits inactive hunters before targeting.
- **A55–A61:** audio rejects silent out-of-range starts and retries invalid device; per-instance light warning and dash recovery preserved; nearby solvent direct action; neutral creature wander and visible-light routing.
- **A62/A64–A68:** normalized pressure trial facing; memory double audible; upgraded sprint cap, per-web-strength, no-audio tutorial bypass and paused recovery.
- **A71/A73–A75:** counter timers for normal hits; flare chase is independent of player hiding; arming feedback; glue slows warden during chase.
- **A78–A82/A84–A85:** player glue LOS, remove revealed mimic host, crank only at actual zero, warden hearing uses real noise, fuse pickup message, canceled wind-up leaves no web, phase teleport cancels old hold.

## New patch evidence boundaries

- A16, A32, A50, A70 and A77 use focused controlled native tests against the archived snapshot and the patched production objects, not the released EXE.
- A33, A72 and A83 are bilingual text corrections checked against the actual bestiary and skill text getters. A72's English text was already corrected; this patch fixes the Chinese copy. No balance changes.
- A63 places the guardian's appearance and end-of-pursuit footsteps at the guardian's position using the production spatial audio API. This is verified by source and by the native compile/link, not by hearing playback through speakers.
- The band of 30 seconds in A16 applies to a continuous run using in-session floor changes. Saved/cold rehydration of this new cross-floor behavior was not tested; this patch does not change save format. Spawn cadence remains floor-entry only.
- No interactive Windows playthrough, Web run, real profile, remote upload or release was performed by this lane.

## First verification pass

- The original production C99 build (163 sources plus resources/link) passed at snapshot `9dbc438`; the same native test assertions reproduced all five targeted failures.
- The patched native executable relinked. Final scoped runtime: actors **498** checks, evolution **52**, localization **17**. The 9-tile boundary, newly reachable far band and 13-tile cutoff passed alongside the new regressions.
- The supplied baseline had an incompatible test-only declaration of `SkillResetAll` in `test_progress.c`; actor verification compiled a scratch copy without that declaration. The actual Progress test file was not modified by this lane.
- The independent world suite fails in `test_candidate_daily.c:204` on targetless instant-control assumptions; the actors patch does not purport to resolve that fixture. Localization and evolution suites passed (17 and 52 checks) on the first patched iteration; atlas-wide audit still reports seven inherited missing CJK glyphs, none in the added text.


- Reused frozen QA probe entry points on the patched production objects. A01–A13 and A17 showed expected results; A14 still reproduced both sides of E09 (stone and successful pickup: wallet restored but no progress; wrench before pickup: progress credited already). The probes used temporary synthetic profiles and did not launch or modify the game UI.

## Collector clawback (A14/E09)

- The same former release probe now distinguishes the two paths correctly: stone + successful pickup restored 1,000 wallet gold and gave one recovery; wrench knockdown without pickup left 800 wallet gold and gave zero.
- Accepted recovery requires positive wallet receipt of tagged Collector gold. Tags survive pooling with ordinary bags; a full wallet cannot erase a bag or claim credit. A split or partially redeemed bag cannot count a second time within one encounter. Recovery state clears on a new run.
- Optional save chunk `0x0011` carries same-floor bag tag amounts and the last credited encounter. Existing SaveBlob and SaveRunProgress layouts remain unchanged. In pre-fix saves older ground bags have no reliable tag; active Collector bounty converted on import is known stolen gold. Do not claim a legacy snapshot can retroactively identify already dropped bags.
- Cold-save/cold-continue native regressions pass for mixed collector bags and repeat pickup of a same-encounter fragment. Final actor suite **528** checks, evolution **52**, localization **17**; the unrelated world test fixture and legacy-profile render-scale assertion still prevent claiming the unintegrated all-domain suite passed.

## Additional original-probe results

- Same probe, newer production objects: 300 generated-floor A51 cases yielded zero respawn overlaps and zero timed-spawn overlaps. The A52 new Hunter regained fresh bait response and A53 inactive Hunter left the decoy intact.
- A57 both hit/miss retained 0.8-second recovery state and 14s cooldown; A58 near-web solvent cleared at charges 0.1, 0.5 and 1.0. A62 stage device succeeded at both 0.20 and 0.70 tiles; the world lane tracks other exact distances. A66 both remaining individual anchors retained equal slowdown.
- A71 both optical/hearing attacks and Scavenger triggered the counter and paused passive drain for the observed interval. A73 an already lit flare still attracted a Light Beast while the player hid. A74 armed at 14.1s showed 0.9s left, and arming after expiry showed no folded decoy. A76 sonar marked both Light Beasts and the Spider separately. A77 confirmed the 12s resistance, refusal banner and reapplication after expiry.
- Several original input scenarios do not produce a comparable pair on the newer simulation. For A75, A78–A82, A84 and A85 do not count this as a successful replay; the status remains source-based and interactive verification is open.
