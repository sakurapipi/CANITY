# Windows presentation modes

**Settings → Display → Presentation Mode** has two independently saved choices.
**CPU Only** is the default, never opens the D3D11 driver, and retains software/GDI.
**GPU Combine** still draws the scene, sprites, UI and effects on the CPU. It lets a
real hardware D3D11 device scale and compose the finished frame, only when needed.
A native 1:1 framebuffer goes straight to GDI without uploading to the GPU. Driver
unavailability or runtime failure latches CPU fallback for the session; choosing
CPU Only and then GPU Combine retries. The menu displays the effective route, which
can differ from the saved selection.

The standalone `present-mode.cfg` is saved atomically under the active local data
directory and is shared across slots in that directory. Neither choosing a mode nor
loading/resetting the sidecar migrates the save layout. It is not a Steam save or
save-chunk field. Missing/unrecognized preferences are read as CPU Only and are not
rewritten. This menu is Windows-only. Neither choice changes Graphics Quality,
Render Resolution, FPS settings, input, or save progression. Driver/compositor,
monitor, and the existing software renderer still limit observable frame rate.

The same backbuffer color coordinates as GDI COLORONCOLOR are used, with integer
pixel-center mapping. D3D11's blt model permits immediately drawing a fallback
frame with GDI in the same HWND; flip model cannot guarantee that fallback once
used. This change does not move the game's CPU rasterizer to a graphics API.

Validation: `test_presentation_settings_native.c` runs the native bilingual menu
with production window messages, both mouse/keyboard paths and an isolated
temporary profile. Run with `hardware` to require active D3D11 on a compatible
PC. `test_gpu_present_native.c` is a supplemental hardware-only readback, resize,
GPU-stage timing and fault-injection probe; its compiler invocation is at the top.
Private/hidden window probes do not establish monitor scanout or whole-game FPS.
In this RTX 4060 sample, p95 GPU-stage completion with 2K letterboxing was 2.73 ms
versus 4.78 ms GDI, and 720p→1440p with black bars 0.63 vs 6.46 ms. Native 2K uses
the original CPU fast path instead of treating one microbenchmark as a gain.
