# RC5 remaining verification (WCG66, native Windows, 2026-12-28)

Baseline: `7cd08a9e321bf48880856e521dd5290bf76428d5`, CANITY 2.5.6 candidate, actual Windows production game objects. The checked candidate is this commit, not the previous RC5 report. Each native executable used a new isolated save profile; no player slot was used.

## Results

| Active harness | Result |
|---|---:|
| Original native 2.56 RC5 | 892/892 |
| Extended production routes | 303/303 |
| Daily/extraction | 404/404 |
| B-17 native input | 34/34 |
| Exit keyboard/gamepad/focus | 31/31 |
| Runtime: update / save / progress / localization / UI | 923 / 794 / 15,353 / 17 / 378 checks, zero failures |

The extended route is part of the default `python tools/build_validate.py` gate. It re-links `tests/test_rc5_modes_route_native.c` against the same production object set as RC5, not a separate mock implementation.

- Classic F1–F8, three no-drain lifts and consumed skip input. Endless F1→F37, seven real upgrade gates. Normal skill/relic choices were confirmed through keyboard dispatch, including double-pick landings. Current gate previews, switches, cancels and confirms a specific nondefault boon. Separate original RC5 reopens the F6 save and rejects duplicate grants. Position and fuses are controlled fixtures, not manual exploration or balance measurement.
- The original campaign could win all five operations by opening the ordinary breaker and touching the exit without doing a single campaign-specific task. Now all five stages enforce bespoke mandatory interactions, with separate optional and hidden objects on their final floor. Checked all 27 fixtures for reachable tiles and held-interact activation; ordinary powered exits blocked before mission completion. Measured all eight landings and five settlements, a mid-operation save/continue and a repeat interaction. New floors use existing serialized furniture flags; old floors without the new markers are not retroactively gated. The native test's fixture supplies fuses and moves the actor to each site, rather than pretending a person walked the map.
- Original practice exposed drill names but no route from gameplay to selecting the eight. Actual More → Practice → F9 now starts each scenario with the correct actor(s), cache, web, trace, scan, or disguised host. F10 cycles the simulation role; tools are loaned. Existing F6/F7 can be overridden by custom gameplay bindings. Exiting to menu, reloading, then continuing recovered the previous normal carry, floor, role/unlocks, bank, difficulty and bestiary. This is input/state verification of all eight setups, not human mastery of all drills.
- More → Campaign menu checked through keyboard and actual row hit-testing: EN at 1280×720 and ZH at 1920×1080; present/absent save indicator × locked/unlocked Endless × keyboard/mouse. Back restores focus to More. Keyboard used a rebound down key; restore/exit and disk save were independently checked.
- Test scope: RC5's B-17 scripted device/ending and input tests, daily receipts, archive unlock ladder and skill definitions are not human three-chapter playthroughs or full per-template balance runs. The original RC5 covers some combinations only as helper assertions (not all 12 anomalies and 12 boons as separately observed effects; not every skill preview as final UI output). Do not report those, deliberate disk-write-failure/date rollback, exhaustive legacy-refund or audiovisual tests as independently accepted by this lane. No user credits/bank, outbound publication, tag or release were touched.
