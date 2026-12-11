# CANITY 2.5.2 native settings and accessibility disposition

Base: `9dbc438` (existing local working-copy edits). IDs are the numbered rows of the frozen 350-item ledger. This scope is ordinary gameplay/UI; no production saves, shared-foreground interaction, upload, or release.

**Later Windows display hotfix:** the dispositions for rows 339 and 340 below describe an earlier candidate. The current Render Resolution setting works in both window modes. An explicit preset sets the actual frame size (including 2560×1440); Auto uses a fixed safe pixel budget. Graphics Quality only changes decorative detail on Windows. The browser keeps its existing canvas scaling policy.

## Changed in this lane

| Row(s) | Remaining problem at base | Repair |
| --- | --- | --- |
| 211 / SAVE31 | Global binding replaced the old tactical shortcut immediately and notified only after changing it. | Identify the occupied tactical slot and ask for a fresh confirming press; cancelling preserves both. |
| 212 / SAVE32 | A held rhythm key can still emit repeat navigation when the safehouse chart relinquishes input. | Retain keyboard ownership for that key until a fresh physical press. |
| 298 / N04 | Lowering Sanity FX already clears distortion and grain, but smoothed stress and vignette can leave visible blur and darkening transiently after toggling off. | Return to neutral perception immediately without changing game sanity, item effects, or lighting. |
| 299 / N05, 343 / UI-R1401 | The new Minimal mode removed the rebound key rather than retaining the essential cue. | Both show control and countdown; Full adds contextual mechanics. |
| 318 / UI-R706 | The event detail card still paints across the actionable pause menu at 800×600 Minimal quality. | Put it below the menu if space permits; suppress it on Pause if no safe area exists. The full map still shows the reference. |
| 321 / UI-R803 | The skill description is still truncated in a single line beside the price. | Move price to title row and use a wrapped description, sized for actual render scale. |
| 339 / UI-R1101 | Applying a windowed resolution while fullscreen is already refused, but the settings row still presents a generic Resolution control. | Mark it Windowed Resolution and display its unavailable state in fullscreen. |
| 340 / UI-R1102 | Existing local edits already differentiate quality-fraction budgets; users still cannot see the actual internal image dimensions on this setting. | Show effective dimensions with the requested percentage without changing quality allocation. |
| 346 / UI-R1502 | Search recomputes on backspace and shows no-match, but the recovery branch hides the actual query when it's most useful. | Keep the editable query visible above results/no-match, in both languages. |

The two QTE rows share one root behavioral fix. These are nine changes, not ten independent defect claims.

## Existing repair evidence (source reviewed, not all replayed independently)

- **204 / SAVE24, 215 / SAVE36:** `ShopLeave`, tree/page navigation and purchase-confirmation clearing reset stale purchase/refund state; refund also requires the same selected node.
- **208 / SAVE28:** `DispatchKey` prioritizes modal actions and translates rebound directional/confirmation inputs and numeric keypad.
- **217 / SAVE38:** the chest footer now describes Esc/M, the actual supported close keys.
- **275–279:** complete Phase action name, tutorial binding-aware prompts and reward-save status, Normal/Auto reset and pass-through for gameplay bindings shadowing T/B.
- **280–285:** native adapter produces controller action holds and menu/pause edges; real elapsed time normalizes yaw; function/navigational/OEM key names, achievement focus correction/wrapping, bounded main menu hit geometry.
- **286–287, 344:** wheel updates settings selection; volume popup emits integer percent.
- **291, 342:** tutorial graduation Enter/Esc handled before ordinary pause, with actual bound keys.
- **295–297, 300–309, 350:** bounded slider X hit; F11 repeat guard; popup geometry/visible scroll agree; Escape binding restored; left/right modifier translation; scrolling remains visible; both keyboard and mouse slider cancellation rollback; viewport conversion; slot refusal is shown; numeric keypad hold aliases; mouse edges normalized; MMB menu and confirm/nav input ownership.
- **310–312:** live SFX bus volume, result text wrapping/layout, FPS fallback. Code evidence only; actual PCM/output/lowest-render-scale layout still needs regression.
- **319–320:** sliders/underlying shop clicks are guarded while rhythm is active; repeated same-coordinate pointer does not take selection ownership. Still needs original real pointer fixture replay.
- **324–326:** controller rhythm lanes, safehouse shoulder tab switches, and focus-edge baselining already exist. Synthetic-controller/physical-controller distinction retained.
- **345, 347–349:** numeric category character suppressed; actual achievement row click geometry and dossier wrapping align; flashlight ignores auto-repeat.

## Not claimed here

- **288–290, 292:** Web lane; **293–294, 322–323, 341:** progression/economy or save lanes; **313–317:** root's B-17 / replacement lane.
- The native probe supplies isolated runtime and controller/input state, not a replay in the original shipping ZIP. No user or native release real save was used. Native desktop smoke and physical gamepad checks are distinct.


## Verification receipt

- Windows C99 native build, `build_validate.py --build-only`: 165 successful stages, no failures (build stages, not test counts).
- The same native-runtime probe against the candidate with the Save lane's widened render-budget arithmetic applied to both controls: 7/25 baseline assertions passed, 25/25 with this lane (includes exact Save-lane renderer object and five tactical-binding assertions). The result distinguishes existing independent quality-scaling behavior from the UI label changes. 1440p actual width: 1264 / 948 / 632 / 316. Without the 64-bit intermediary, the Windows baseline wraps the quality budget; its production screenshot geometry is not valid for the skills checklist.
- The event card overlap assertion passed on both branches for this simulated session; give the fix code evidence only until the exact original private-window screenshot route is replayed. Current tests cover menu geometry/label callbacks and native simulated input; desktop click-through, actual controller and lowest rendered frames are not claimed.
