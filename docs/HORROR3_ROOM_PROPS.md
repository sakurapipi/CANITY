# Seven apparatuses: local art & acceptance

The exhibit is the actionable object, not a second prop standing next to an invisible trigger. Originals: the RC2 design in `docs/THEME_ROOMS_RC2.md`, the older landmark identities, and the shipped 2.5.3 room archetypes and interaction definitions. Existing seed layouts, hatch/control IDs, public effect/cost, tutorials, sprite slot numbers and save serialization are untouched. CPU volume and native D3D11 receive the same mesh; D3D retains material wear and shadow detail.

| Encounter | Physical silhouette and readout | Local preparation controls |
| --- | --- | --- |
| Resonance well | Two opposite, hollow flared copper horns, patina at joints; recessed grate and visible crank | Tuning horn and return valve |
| Debt vault | Six rows of twin blue-steel drawers with separate handles and a four-drum counter; escrow drawer extends | Ledger punch and return bin |
| Overload beacon | Unequal stacks of porcelain skirts, open copper switch blades; active tips and collar light | Distinct left/right charge isolators |
| Vital exchange | Offset feed and lower return tank with different liquid levels, full circuit and isolation wheel | Local gauges and two directional controls |
| Swap gate | Two off-axis unequal arches with separate shoes; moving rail shoes rather than a solid portal | Paired rail relays |
| Madness covenant | Cast C-frame press, weighted ram, stamped seat and growth under the arm | Seal die and cancellation treadle |
| Borrowed heart | Open spine/rib suspension, dial embedded in the heart and pendulum | Winding wheel and the offering tray |

Rendering reads the actual preparation mask, opening animation, event timer, and spent flag. The underlying rules decide when those states apply. The drawing cannot issue an effect or mutate a save. The four states belong to the 3D apparatus; the legacy sprites keep their original three-state + motion slot convention.

## Reproduce

Build current game objects with the repository native build, or provide matching objects for all untouched source files. From the root with the native MinGW toolchain on PATH:

    python -X utf8 tools/validate_horror3_props.py
    python -X utf8 tools/gallery_horror3_props.py work/depth-test-props

The first command supports `--objects PATH --resource PATH`. It compiles this checkout's renderer and sprites into a private output directory. Each native process uses its own new `depth-test` profile; no existing save/foreground is used. The second command requires Pillow and only resizes/labels unmodified frames.

* `rooms-run.txt`, `room{0..6}-{A,B}-{Combine,CPU}.ppm`: actual generated floors (seeds 9253 and 9254), genuine collision-checked entry, production held-key interactions, refusal before prep and with insufficient resources, preparation, cancellation/recovery where supported, exact settlement, save-before-activation and continue-after-spending, plus swap-target recovery. Both backends repeat the route independently.
* `props-run.txt`, `props-{0..6}-s{0..3}-{Combine,CPU}.ppm`: isolated controlled inspection of the production mesh, four distinct geometry states and raster outputs, identical submitted centre geometry on both backends and no centre mesh vertex outside its original cell. The plain inspection plinth is **not** in gameplay.
* `dossier-{0..6}.ppm`: actual Help → Theme Rooms pages; `portrait-*.ppm`: real finished archive/fallback sprite art. The three-axis distinctions are independently authored control models, centre models and guide display (not three new interactions).
* The native check requires D3D11 **volume** disposition (4), not a GPU-enabled setting, wall-only path or CPU fallback. This is focused automated traversal and frame inspection; it does not certify a human full-run, subjective balance, or elapsed FPS.
