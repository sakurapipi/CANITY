# CANITY 2.5.2 web repair evidence

Baseline: local 2.5.2 snapshot `9dbc438` (includes the user's original edits).
WCG66; Edge headless on loopback with fresh, isolated browser storage.
Touch tests are simulated through real browser touch input, not a physical device.

| Ledger ID | Disposition | Evidence |
| --- | --- | --- |
| W02 | Already fixed | Normal gaming route: focus the displayed Close map button, Enter closes the full map (3 to 0); view direction unchanged. Before/after build. |
| W07 | Already fixed by browser-native behavior | Snapshot omits desktop-only resolution picker on Web; real browser fullscreen toolbar toggled in an isolated tab and synced aria-pressed. The desktop Windows setting is not affected. |
| W10 | Already fixed | Headless Edge measured 29.99 rendered frames per second after selecting 30 FPS through the visible Display menu. |
| W38 | Fixed in this branch | Snapshot: first unclicked mouse movement leaves touch mode active and yaw unchanged; first swipe after switching to mouse changes mode but not yaw. Candidate: first movement switches to mouse and changes yaw, first return swipe changes yaw without a second gesture. Key lookup and active-game guards are retained. |

Tests: `python -X utf8 tools/tests/browser_hybrid_input_regression.py` and
`python -X utf8 tools/tests/browser_display_regression.py` after `python -X utf8 tools/build_web.py`.

## Menu and input follow-up

| Ledger ID | Disposition | Evidence |
| --- | --- | --- |
| W08 | Fixed residual locale mismatch | Existing English buttons worked, but the English locale still exposed Chinese save-slot names and accessible labels. Real settings language switch now verifies English slot options, accessible names and skill-search prompt. |
| W11 | Already fixed | Held desktop mouse drag updates skill-tree drag state 0 → 1 → 0 on both the snapshot and this build. |
| W23 | Fixed | Snapshot desktop live run: clicking the native slot picker traps focus and two Escapes do not pause. Candidate hides all save controls during active play; Esc pauses normally and restores the controls. |
| W46 | Shared overlay fixed; full in-run purchase route still pending | Snapshot tree displays browser navigation on desktop. Candidate hides it in desktop mode and contains touch controls in a two-column left grid. Normal menu-to-tree tested; the same flag styles the in-run tree but purchase was not replayed in this test. |

Browser regression: `python -X utf8 tools/tests/browser_menu_chrome_regression.py`. Both original and candidate runs used normal menu actions and fresh Edge contexts; emulated touch is not physical phone testing.

## Web ledger disposition (53 rows)

The table records validation on WCG66 only. **Passed** means the stated behavior was observed on the candidate package, not that every original reported route or packaging mode was rerun. **Source** means the snapshot already contains a relevant change but the original flow is not verified. W22 and W52 are not scored ledger rows.

| ID | Disposition and verification |
| --- | --- |
| W01 | Passed ordinary invalid-file selection: visible, live-region error; gameplay-specific import not replayed because controls now require title/pause. |
| W02 | Passed keyboard map close on baseline and candidate. |
| W03 | Source: Web mouse-look gate rejects input while full map is open; keyboard map route did not change yaw. No dedicated mouse-delta case. |
| W04 | Passed at simulated 667×320: the same Saves control opens and closes its drawer. |
| W05 | Passed desktop 800×600: touch navigation buttons are hidden rather than overlaid by save tools. |
| W06 | Passed desktop 800×600: real menu track decodes and soundtrack duration exceeds the 16 s fallback. |
| W07 | Passed actual browser fullscreen; native-only resolution selector is no longer exposed on Web. |
| W08 | Fixed residual options/labels; actual EN language settings transition verified. |
| W09 | Passed accessible title menu selected-option announcements via the live status element. Full screen-reader device test pending. |
| W10 | Passed: 29.95 FPS on the candidate at 30 FPS, 29.99 on the incoming snapshot. |
| W11 | Passed actual desktop mouse tree pan on snapshot and candidate. |
| W12 | Passed simulated swipe from non-action canvas into the start card: no entry until a genuine tap. |
| W13 | Passed a normally restricted fullscreen iframe: denial label remains visible. |
| W14 | Passed mouse handoff while portrait: touch-only rotate cover disappears. |
| W15 | Source: Phase button resolves ACT_PHASE_TELE from current bindings instead of emitting fixed Q. Rebind flow pending. |
| W16 | Source: export removes download anchor and revokes its object URL. Repeated real-download timing pending. |
| W17 | Source: skill search has a native input and a composition-aware text path. Physical keyboard/IME behavior pending. |
| W18 | Source: help-book search consumes letter keys before normal navigation in text mode; complete CRANK WALK lookup pending. |
| W19 | Source: help manual right-pane text is separately scrollable. Original cut line and small-window reading pending. |
| W20 | Source: Web Quit publishes a reason and invites manual tab close only after successful save. Normal quit route pending. |
| W21 | Source: slot writes compare the current slot copy before writing; exact two-tab stale edit not rerun. |
| W23 | Fixed and passed normal desktop play, trapped Escape reproduced on incoming snapshot. |
| W24 | Passed simulated rotating live training run: game pauses and stays paused while the rotate cover is visible. |
| W25 | Passed normal offline start: exploratory soundtrack falls back to 16 seconds, reconnect restores the decoded 72-second soundtrack while the game is still active. |
| W26 | Source: unavailable-storage errors are caught by the UI and shown via the live region. Sandboxed iframe export pending. |
| W27 | Source: routed clicks call LockClick for the lock overlay. Original training-lock route pending. |
| W28 | Source: training buttons moved away from the upper instruction area; narrow layouts pending. Related fixed-height tutorial R04 tracked separately. |
| W29 | Source: actual guided state now exposes a touch Practice arena shortcut. Full entry/exit route pending. |
| W30 | Fixed and verified through the exact real-game path on 960×540 simulated touch: equip Sling through tactical inventory, hold/release the visible Throw control, then inspect Sling 3→2 and the first-throw pickup hint. Before: 'HOLD RMB TO CHARGE, RELEASE TO THROW.' After: 'HOLD THROW TO CHARGE, RELEASE TO THROW.' Windows wording is untouched. Raster capture: tools/tests/browser_touch_throw_hint_regression.py. |
| W31 | Passed held touch drag in Threat Bank: caption changes while finger is still held. Outside-release behaviour was not rechecked. |
| W32 | Mechanism passed: picker is reset after selection. Real quota rejection and same-file retry not replayed. |
| W33 | Fixed on b26afd1-based standalone. At simulated English 960×540, the last CARRY glyph moved from y301 (overlapping CONTRACT at y299) to y237. Tier captions and footer also remain separate from the control bar. Test: browser_bank_layout_regression.py. |
| W34 | Source: import freezes further writes and immediately reloads; actual active-run save tools hidden. Valid import plus reload not rerun. |
| W35 | Source: touch Cancel throw action is connected, uses current binding. Live SLING inventory conservation pending. |
| W36 | Source: shop card rendering dedicates and trims a current price line. Original paid purchase pending. |
| W37 | Source: touch Arm decoy is an independent action from character ability. Part of original training route pending. |
| W38 | Fixed and passed first unclicked mouse movement and first return swipe in real browser. |
| W39 | Mechanism passed: Windows download link opens a separate tab. Full local popup/navigation flow pending. |
| W40 | Source: calibration explicitly suspends timing and music when unfocused. Real iframe PCM/visibility comparison pending. |
| W41 | Source: muted SFX returns before music duck is requested. Real gain/PCM test pending. |
| W42 | Source: recovery card rendering splits details and status into separate lines. Original Chinese 960×540 layout pending. |
| W43 | Source: cinematic no longer advertises live touch-look state, allowing canvas interactions; full story intro tap pending. |
| W44 | Source: HUD normalizes sanity by actual maximum. Lumen 110 → 100% route pending. |
| W45 | Source: dedicated, remap-aware Ultimate touch control. Real phase/ultimate contrast in F8 pending. |
| W46 | Fixed shared visual layer; normal menu-to-tree browser route proved desktop absent and touch grid on left. Original paid in-run tree flow pending. |
| W47 | Source: active calibration now follows wall-clock intervals after playback starts. Original controlled foreground-stall run pending. |
| W48 | Source: hide and leave prompts draw the current Interact binding. Real remapped Z route pending. |
| W49 | Source: touch menu dispatch sends logical menu actions instead of a legacy physical key. Original skill draft and charging station route pending. |
| W50 | Source: result handler accepts logical Cancel as well as Confirm. Original two result paths pending. |
| W51 | Source: a separate Space-based Rhythm action is available while hiding, independent of Dodge binding. Live remapped case pending. |
| W53 | Source: rhythm controls reject new activation against a current non-rhythm frame even if browser CSS was stale. End-of-chart timing test pending. |
| W54 | Source: touch achievement category buttons and touch-mode setup now route directly to the category function. Original exact view route pending. |
| W55 | Mechanism passed: save chrome disappears entirely in an active game. Original Endless F3 HUD screenshots not replayed. |

Smoke: `python -X utf8 tools/tests/browser_web_shell_status_regression.py`.

### Shared tutorial confirmation

R04 was separately exercised on root candidate b26afd1 standalone in Edge at 1280×720 and 1600×900. Lessons 1/2 recover the full text (including 'far remains.' and 'crosshair.') and leave the central diamond/target and HUD visible. Lesson 10 was not replayed in this browser run. A previous 2d76033 render, before the 64-bit render budget correction, covered almost the full viewport and was not accepted.

### Mixed Windows/Web ledger block

- Row 288: fixed and run in Edge at 1280×720 on b26afd1-based packages. Before: pointer row click highlighted but did not open SFX; keyboard opened the dialog; the knob stayed x788 throughout a held drag. After: row click opened the dialog, track tap moved x788→515, Escape restored x788, held drag moved x515→763 and remained there on release without committing until Confirm. Browser logical coordinates are converted exactly once; native handling is unchanged. Regression: `tools/tests/browser_settings_slider_regression.py`.
- Row 289: already fixed and verified through actual Gamma 1.00→1.60 in the same stable training scene. Mean luma in the left wall control ROI was 19.593 in both before frames and 21.628 after applying and resuming.
- Row 290: already fixed and verified by actual HUD after enabling Show FPS: frame stats displayed FPS 46, 24.5/29.2 ms, 979×551. This is a single frame observation, not a sustained performance claim.
- Row 292 (M01): source guards game-over clicks with RowRect; exact Classic victory click replay not completed. An isolated older fixture imported but the normal Continue route did not reach a playable state in this brief replay. Do not credit end-to-end.

Narrow viewport limitation observed during W30: at simulated touch 960×540, the long guided-course panel still crosses the central lesson diamond and overlaps transient hint text. This does not invalidate the two tested desktop R04 viewport results, but is not a mobile R04 pass.
