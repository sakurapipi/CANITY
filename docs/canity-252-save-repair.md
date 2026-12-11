# CANITY 2.5.2 — save/migration lane dispositions

Baseline: local repair snapshot 9dbc438 (v2.5.1 tag 7fbeb27 plus already-present user changes). Evidence below is source comparison unless identified as a native regression. "Baseline candidate" means a relevant change is present, not that the original reproduction ran successfully. No foreground EXE, real profiles, or browser tested by this lane.

| Audit ID | Baseline / disposition | Evidence or limitation |
|---|---|---|
| SAVE01 | Baseline candidate | Removed one-million carry ceiling in save/load; high-carry native regression. |
| SAVE02 | Baseline candidate | RestoreRunInventory uses current BottleCap rather than differing hard-coded item ceilings; dynamic-upgrade scenario not rerun in this lane yet. |
| SAVE03 | Baseline candidate | RestoreRunProgress persists run-wide searches separately from floor count; native regression. |
| SAVE04 | Baseline candidate | CaptureRunProgress and CatchCountRestore preserve both counters; native regression checks totals, not damage and award separately. |
| SAVE05 | Baseline candidate | Tactical shot array cleared before RestoreEvolutionChunks now; original projectile-impact flow not rerun. |
| SAVE06 | Baseline candidate | Recovery/bounty counter is in run chunk; native regression checks value, not later achievement award. |
| SAVE07 | Baseline candidate | Settings-only capture now stores difficultyPlus1; original training settings flow not rerun. |
| SAVE08 | Baseline candidate | Run chunk restores rhythm cooldown after CalibResetRun; native regression. |
| SAVE09 | Baseline candidate | Restores escaped-Mimic counter; native regression checks counter, not Endless score. |
| SAVE10 | Verified on modern Windows | The product manifest selects UTF-8 for native narrow paths; the real save and cold Continue paths passed with ASCII, CJK and emoji directories on WCG66. Older Windows remains a gap. |
| SAVE11 | Baseline candidate | Stable legacy refund saturates at available bank headroom; preview still rejects overflow. Near-ceiling legacy case not rerun. |
| SAVE12 | Baseline candidate | Same-day migrated Daily with missing rule stream now re-seeds by its saved day and floor; original multi-process stock comparison not rerun. |
| SAVE13 | Baseline candidate | Hard cap 999 no longer applies to Endless; 1,000-floor synthetic repro not rerun. |
| SAVE14 | Baseline candidate | Slot choice save failure sets SAVE_ERR_SLOT_CHOICE and settings banner handles it; original read-sharing case not rerun. |
| SAVE15 | Repair candidate | Track successful backup selection through load and show an amber warning on title/pause without treating recovery as write failure. |
| SAVE16 | Baseline candidate | Settings is now included in save-failure banner; original read-sharing case not rerun. |
| SAVE17 | Baseline candidate | When a preference exists, invalid files in other slots cannot supersede it by timestamp. |
| SAVE20 | Baseline candidate | VkName supplies F1–F12 and save loader accepts keys with names; physical F8 not used. |
| SAVE21 | Baseline candidate | Run progress chunk captures and restores story trial; timing/role interaction owned by root. |
| SAVE23 | Baseline candidate | Smoke/glue pools capture and restore; native regression. |
| SAVE24 | Baseline candidate; UI cross-check | Purchase confirmation clears across safehouse transitions; pointer repro remains a UI verification. |
| SAVE25 | Baseline candidate | Native WM_CLOSE retries without destroying window on save failure; original GUI case not rerun by this lane. |
| SAVE26 | Baseline candidate | Selected tactical item persists independently of stock; native regression. |
| SAVE27 | Baseline candidate | In-run achievement credit, unlock and progress roll back on write failure; successful receipt follows write. |
| SAVE28 | Baseline candidate; UI cross-check | Exit decision dispatch translates remapped navigation/confirm and NumPad digits. |
| SAVE29 | Baseline candidate | Autosave ticks before state-specific returns, with cinematic/rhythm guards. |
| SAVE30 | Baseline candidate; progression cross-check | New shop roll resets old product cooldowns; same-floor native stock can still restore its countdown. |
| SAVE31 | Open pending UI cross-check | Original report concerns conflict at live capture, not sanitize-on-load. Do not count it addressed from the loader alone. |
| SAVE32 | Open pending UI cross-check | Repeat input is ignored during active chart; still needs a proof of handoff into safehouse menu. |
| SAVE34 | Baseline candidate | Player status snapshot restores timed slow after ClearFx; original Scavenger movement repro not rerun by this lane. |
| SAVE35 | Baseline candidate | Wrench cooldown in same-floor snapshot; native regression. |
| SAVE36 | Baseline candidate; UI cross-check | Confirmation now matches exact refund node/scope; original navigate-between-presses route not rerun by this lane. |
| SAVE37 | Baseline candidate | Echo ring and mark snapshots captured/restored separately; native regression checks actual saved marker record, not rendered map. |
| SAVE38 | Baseline candidate; UI cross-check | Lockbox footer now states Mouse and Esc/M; original rendered text check not rerun. |
| SAVE39 | Partial baseline, repair candidate | Baseline preserved hide count but left the quiet timer process-local; repair adds backwards-readable same-floor quiet history and native regression. |
| SAVE40 | Baseline candidate; world cross-check | Real vault is identified before supply-cache handling; Windows dial/search route not rerun. |
| SAVE41 | Baseline candidate | Run chunk preserves ghostStillT; native regression checks history, not full one-hit-from-defeat Breath Sync flow. |
| SAVE42 | Baseline candidate | New run clamps stamina after clearing the previous run's cards; original two-mode rollover not rerun by this lane. |

## Native acceptance and remaining limits

- Windows C99 test link using the same local snapshot's production objects and rebuilt modified translation units (strict production flags). Generated profiles only. Run-disposition cases were first exercised separately: 32 checks passed. The complete Save suite passed 770 checks after correcting the renderer arithmetic; the historical-fixture run passed 23 checks and all five files. The failed baseline reproduction showed that 6.75 seconds of quiet time became zero after Save / Load / Continue, even though the prior two hides survived.
- Confirmed round trips for SAVE01, SAVE03, SAVE04, SAVE06, SAVE08, SAVE09, SAVE23, SAVE26, SAVE34, SAVE35, SAVE37, and SAVE41 through the actual save and Continue functions. These assertions verify the saved fields/effects they exercise, not all downstream behavioral examples from the original report.
- SAVE15: Valid primary yields the latest 230G with no notice; an interrupted primary falls back to 100G with recovery provenance and no write error; subsequent healthy save and load return 125G and clear the notice. Native compile verified UI integration; no foreground screenshot claimed.
- SAVE39: Accepted the old run-progress chunk prefix as before and appended only the elapsed quiet clock without adding another chunk; reset appropriately when the save does not correspond to the current floor. Native tests verify retained 6.75 seconds and a third hide still triggers the Scavenger.
- Fixed a separate regression in the user's local render-cap change (do not count as another one of the prior 350). Windows long is 32-bit: 480,000 × 100 × 100 before division produced a 50,503-pixel cap, reducing an 800×600 framebuffer to 259×194. Fixed by widening the multiplication to int64_t; the snapshot now passes the save-slot display test at both 100% and 75%.
- Full combined native gate is separate: baseline needed a stale SkillResetAll declaration removed in progress tests and had unrelated pre-existing partition/runtime gates; integration remains responsible for verifying all domains. No push or production profile tested.

## SAVE10 native path verification

On the native WCG66 OS with system ACP 936, the same production-object harness linked against the previous game manifest saved and continued normally in ASCII and Chinese test folders. The non-ACP emoji folder failed on its first save with Windows error 123. The only change in the comparison binary was the manifest's process UTF-8 code page. Its ACP was 65001, and all three disjoint test directories durably saved both primary and backup, then recovered 230G on F1 via a separate process. The checked-in dedicated test was also linked to the exact updated game resource and passed all three controls. This does not claim support for every sub-system path, paths beyond MAX_PATH or Windows versions older than Windows 10 version 1903. The validation gate links the application resource and uses fresh temporary profiles.
