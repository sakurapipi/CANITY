# CANITY 2.5.3 local: restoring the seven encounter rooms

Source baseline: a6606fc7. Room silhouettes follow the original authored apparatus in
`src/domain/sprites/sprite_room_devices.c`. Room contents, generators, collision, save data,
the underlying encounters and the 20-step tutorial are not replaced.

| Room | What the player sees | Checked encounter result |
|------|-----------------------|------------------------|
| Resonance Well | Open well, resonator collars, two unequal pipes | 20 battery; nearby player noise redirected to the landmark for 45 s |
| Debt Vault | Twelve drawers, steel fascia and mechanical register | Confirmation/cancel; 125 gold staked from 500 on this fixture, marked chest loot summed to 100–150; noise ×1.25 during 75 s |
| Overload Beacon | Three raised induction rings and coil assemblies | 25 battery; full map for 35 s, first 15 s free of normal map drain |
| Transplant Pods | Twin connected fluid columns | Both directions: 20 battery for up to 35 sanity, or 20 sanity for up to 50 battery, obeying caps |
| Return Frames | Offset open frames and two operable side relays | Requires both controls and a valid swap target. Invalidating the target before completion does not charge stamina; successful exchange costs 40 and stuns the target for 5 s |
| Covenant Press | Uprights, wedge, open press throat and die | Confirmation/cancel; 175 gold on this fixture, base chest gold ×1.25 and noise ×1.35 for the run |
| Borrowed Heart | Rib cage surrounding an organ with a small dial and pendulum | 1 flare; 20 s event, expiry is part of the original rules |

The older single-switch description for Return Frames does not reflect the two-relay
preparation requirement in the 2.5.2 release. In the previous build both required relays
were invisible in 2D and volumetric rendering. Both are now visible; no need to weaken the gate.

Left hand: no wrist light, no light diffuser, no substitute flashlight model. A held flare
is not a lit flare. On/off changes scene illumination, not the held mesh or number of vertices.
No change to battery, beam distance or flare deployment rules.

## Acceptance and limits

`tests/test_horror_room_flow.c` creates normal seeded floors with the actual normal-start
mechanism, finds traversable routes from outside, checks intermediate positions against the
game collision function and operates original hold interactions via the current E binding.
It checks rejection, preparation, save/continue, completion, repeat spending, and a further
save/continue after the effect. A/B used seeds 9253/9254. The fixture sets player resources;
the swap case positions one qualifying hunter and explicitly removes/reintroduces it to
prove failure recovery. It does not solve every vault lock puzzle, play a full game, or use physical inputs.

Each layout is actually rendered with both CPU volumetrics and the D3D11 volume pass (not a
wall-only acceleration fallback). The 28 captures are the prepared camera's view of the
generated encounter before interaction; they are not 28 separate playthroughs. The isolated
`tests/test_renewal_world.c` additionally compares the *full geometry hash* of held hands
on/off, checks no special hand-lamp material remains and checks the framebuffers still differ.

To build on Windows with the normal MinGW release objects, compile the new room fixture with
`-std=c99 -O2 -Wall -Wextra -Werror -Iinclude`. Link all engine objects except standalone
`src_loop_frame.c.o` (the fixture includes that source), use the current render object, and
include the game's actual `res/canity_res.o`, the three test cursor/capture linker wrappers
and gdi32/user32/winmm. Run offscreen in an isolated directory with `depth-test` in
`CANITY_DATA_DIR` and `CANITY_DEPTH_MODE=combine`. Keep its generated PPM images and
stdout locally; tests never touch the player's active profile or foreground game.
