# CANITY 2.5.6 RC6: role skill presentation follow-up

Baseline: 3d4b2e187c3f5648ddd7466612663105e06fff7c (integrated RC6 candidate). User reported seeing only a circle when deploying the role double. This fix does not adjust a skill, costs, cooldowns, range, noise, actor collision or save format.

**Root cause:** native CPU/Combine share the volumetric scene builder. The PROTOCOL_TRACE branch of scenery3 submitted only a ground circle regardless of the role, whereas the classic/Web sprite route submits SPR_ABILITY_FIELD or SPR_ABILITY_DOUBLE. The skill remains active; the geometry was missing. The two volumetric counterparts restore the existing sprite silhouettes and colors, with direction supplied by the current runtime marker rather than the camera. Ground circle is retained. No new light source or gameplay entity is created.

## Evidence

- before.log: real Mason activation succeeds; model vertices above .12m within the marker bounds = 0. The regression fails.
- after.log: equivalent active state gives Mason 754 and Lumen 1848 raised vertices. Both marker types persist beyond 0.85s, when the original hand-use animation ends; the 2D RenderSprites path still draws them. The marker disappears upon actual duration expiry; Lumen moves and disappears on direct contact (no upgraded tail). Survivor and Ward hand animation and Ward first-hit protection/impact expiry also verified. The ordinary throwable's folded/armed model and armed ring remain present until expiration.
- active-contact.png: the actual 432x288 native framebuffer before full-screen overlays from the production scene3 route for Mason and Lumen, viewed from behind, side and front. Six CPU-only frames and six actual D3D11 Combine frames (not fallback). The screen captures preserve the original ring and visibly restore the figure/barrier.
- hands-decoy-contact.png: four role activation frames and the separate folded/armed throwable rendered on CPU and D3D11. Geometry/API assertions check early hand and active/expired states; no global HUD changes.
- For both role markers, CPU and D3D11 visible frames differ from the natural-expiry baseline from all three directions. Placing a full wall between player and marker makes active/expired frames byte-identical; no through-wall marker leak.
- Real GPU-route check: PlatGpuWallDisposition()==PLAT_GPU_WALL_DISP_VOLUME. CPU check: PlatGpuWallRoute()==PLAT_GPU_WALL_OFF. Classic sprite path is tested on native only; no actual browser/Wasm runtime is claimed.

Executed on WCG66 with isolated worktree/cache and unique CANITY_DATA_DIR; no visible windows or audio initialization, no user profile/saves, no game executable replacement. The synthetic empty map and real skill public runtime isolate the defect; not a complete campaign/playthrough or subjective art acceptance.

Reproduce by linking tests/test_role_visuals_native.c (which includes render.c; omit src_render.c.o) to all current native build objects plus res/canity_res.o. Strict C99 flags as build_validate.py, link gdi32/user32/winmm and wrap PlatShowCursor/PlatSetCapture/PlatSetCursorPos. Run with argument frames, an isolated CANITY_DATA_DIR containing role-verify, and CANITY_DEPTH_MODE=cpu; the probe explicitly switches modes while keeping isolated preferences.
