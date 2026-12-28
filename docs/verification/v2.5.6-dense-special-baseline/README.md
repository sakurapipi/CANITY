# Dense-layout and endless effects native baseline

Frozen production source: 264648aca517ead8abdbe85e17260649d219ef3c.
177 matched production objects; include digest
2900ca7461c0605c668cb18a5822fa665dc5f38f3ee7b5b509ecf34c1505826b.
All game code linked from the completed frozen cache; the test sources
and the logger wrappers were the only separately compiled units.
No production code was modified during this test round. Offscreen CPU only.
Each executable used an isolated save directory.

## 72 paired real generated floors

48 classic + 24 endless (11/18/26/36). Each case uses actual accepted
normal/endless StartGame followed by fixed seed, initial depth and production
GenerateLevel. The historical 257 comparison uses identical entry and seed
with its own generation marker. No geometry or loot coordinates are
manufactured by the test. Terrain observer wraps the production anomaly
pass, delegates to it unchanged and records pre/post map cells.
- 258 active crates 434 real recess / 660 total = 65.76%, including
  434/575 = 75.48% of eligible boxes. Old 257: 82/660 = 12.42%.
  Total includes excluded mimic/event/vault categories, separately counted.
- 258 hides 295/328 = 89.94% versus old 183/329 = 55.62%.
- 258 fixed fixtures 231/306 = 75.49%; all environmental fixture
  categories 231/504 = 45.83% true fixed recesses. Non-fixed doors, mobile
  carts and floor hazards are counted, not hidden from the denominator.
- 12/12 living-wall and 12/12 fractured-space targeted generated floors
  changed actual terrain. Every changed-floor topology gate passed,
  no original passage was closed, and fracture had a certified actual
  shortcut of an existing distant connected pair.
- Actual LOS/range reach, swept navigation and required route passed.
  Production forward/sprint movement followed the real collision-aware
  route to exit and returned: 9,472 edges, 103,645 movement ticks,
  0 blocked traversal failures. Enemy AI and vitals were deliberately
  not advanced during geometry traversal; this is not a human survival run.
- Actual disk Save/LoadSettings/Continue for markers 0, 256, 257 and
  258 on separately generated historical/new maps: same-seed fingerprints,
  exact map/box/hide/exit/breaker coordinates and next-floor marker all pass.
- Same-source tool suite independently included actual unknown marker 259
  serialization, write/reject, attempted SaveGame, and byte-for-byte
  preservation of the input (169/169, zero failures). This is not a
  declaration-only version test. Its first-party log was the tools
  completion-264648 test_alcove_interaction_native stdout; source receipt
  177 and include 2900ca74, object-set digest 858d337c.

Dense map harness: **3,804 checks, 0 failures**; process exit 0.
Exact CSV rows and summary in layout.csv / layout.log.

## 48 actual F11/F36 anomaly and boon probes

Endless harness uses real StartGame, a legal deterministic run seed,
production generated floor, legal boon Offer/Pick (no direct rank writes),
actual E inputs and movement/consumer functions, actual CPU pixels for
dark adaptation, and disk cold-Continue/duplicate-boon protection.
The pursuit reward uses a controlled *legal* generated LOS pursuit and
subsequent distant occluded actor condition (not a human chase or a
claimed test of AI pursuit selection), and actual RunEconomyTick payout
and cold-Continue duplicate prevention.

Final: **46 local positive rows, two MUTE rows with matching externally
verified audio subeffects, zero local failures**; process exit 0.
MUTE external status is retained in CSV rather than forged as locally
tested. Same production SHA audio worker measurements:
- F11 room RMS 0.0108627 -> 0; crisis RMS 0.0620466, prior 257 RMS
  0.0108627; real ambient event calls 1 -> 0, active event and expiry
  warning each 1.
- F36 room RMS 0.0190768 -> 0; crisis RMS 0.0679587, prior 257 RMS
  0.0190768; real ambient event calls 1 -> 0, active event and expiry
  warning each 1.
- The independent combined menu/audio harness overall 46/47 had an
  unrelated menu failure; only the executed MUTE audio subcases are
  cited as positive here, not misreported as a full suite pass.

Highlights:
- Both actual dark-floor switch circuits initially off, E changes lamp
  0 -> 1; floor gold 142->162 / 793->941.
- Metal steps 7.8->9.75 and 6.24->7.8; searches unchanged; matched real
  ordinary crate payouts 74->84 / 302->356.
- Power failure measured drain x1.25 and actual 16 same-seed legacy/new
  loot pairs: battery boxes 7->10 and 15->20.
- Hypothermia actual stamina recovery 18->15.3 and +0.5 sanity in actual
  one-second hiding regeneration. Both covers entered by real E.
- Spider Nest: solvent present, actual ordinary web lifetime 30s. Spawn
  occurrence was tied in the limited 12-pair samples (10/12 and 11/12),
  which does not independently quantify the theoretical spawn increase.
- Gold curse matched ordinary crate 66->78 and 302->384; actual
  committed visible threat tier +1 in the selected crossing condition.
- Rust: short E cancels, first long E repairs 99->98 without activating,
  independent second E starts steam with 10.704s remaining at observation.
- Living terrain +2 cells on both samples; ordinary box counts 8->10
  and 11->11 under upper budget. Fracture +3 cells, gate actual successful
  use 2->1 and correct destination.
- Hunt: real escape credit 79->98 and 100->125; disk Continue repeated
  pursuit pays 0, not another reward. Silent Pact 16-pair noisy-lure
  box counts 6->4 and 8->2, three pre-existing stones retained and
  acoustic countermeasure present.
- All 24 boon rows complete actual consumers and saved rank/duplicate
  choice gates; mechanical wrist 0.22222->0.26144, silent stride
  7.8->6.63 with search/sprint unchanged, real E progress 0.100->0.115,
  deep search +12 battery, breath +8 once, needle settling 0.45119->0.49842,
  salvage 3->3->2, actual wrench motion 2.8->3.22. Dark adaptation
  same-view sampled pixel luminance increases on both depths.

The first executable endless attempt is preserved in endless-first.csv
and endless-first.log: 42 local green, two external audio rows, four
red. Test-harness causes were identified and fixed without altering
production: missing viable unlocked legal ordinary box at selected F11
seed -> search bounded fixed seeds for matched same slot/content/location
with real E; absent full frame refresh for hide focus -> actual Update
reads the target; profile initial carry differences applied a shared 3%
noise factor -> fix initial wallet and event circumstances for both arms,
not production multiplier. A preceding compilation error was local test
includes/indentation, as recorded in receipt-both. The final test source
was rebuilt and actually rerun; final exact outputs in endless.csv/log
and receipt-endless.json. Raw layouts and no-sample/failed attempts are
not represented as passes.

## Reproduce

Run on a coordinator-assigned CPU window, from the test checkout:
`python tools/run_dense_special.py <matching-production-root> <exact-source-sha> both`
The runner checks source tree/headers/all cached object hashes and uses
separate test profiles. It links only the two source test harnesses, not
the game. Equivalent launcher may link the exact normal native object
set with the four window-only wraps and the passive topology observer.
New production SHAs require truly matching newly built objects and
their own new receipt. No user save, foreground application, remote
branch, or protected material was changed. Subjective sound quality,
balance and entire real 36-floor human survival remain distinct.
