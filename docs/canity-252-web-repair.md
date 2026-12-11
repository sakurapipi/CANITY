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
