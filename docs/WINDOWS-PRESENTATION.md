# Windows presentation modes

**Settings → Display → Presentation Mode** has two independently saved choices.
**CPU Only** is the default, never opens the D3D11 driver, and retains software/GDI.
**GPU Combine** still draws the scene, sprites, UI and effects on the CPU. It lets a
real hardware D3D11 device scale and compose the finished frame, only when needed.
A native 1:1 framebuffer goes straight to GDI without uploading to the GPU.
A scaled/letterboxed frame can start one background hardware-device initialization;
identical full-quality frames continue on CPU while it is pending. The window thread
alone creates or resizes the swapchain when the device is ready. The Windows-selected
hardware adapter is used; software/remote adapters are rejected. A removed/reset
device immediately falls back on CPU, then can recover automatically after 1 s and
4 s (at most two automatic attempts per explicit selection). Missing runtimes,
unsupported adapters, other driver errors, or failures after the retry budget
stay on CPU until the player changes modes. Switching back to CPU during a cold
start does not join the driver thread or borrow a stale device later.
The menu shows the effective route, which can differ from the saved selection;
an idle menu refreshes when a pending device finishes, without drawing a stream
of frames just to poll it.

The standalone `present-mode.cfg` is saved atomically under the active local data
directory and is shared across slots in that directory. Neither choosing a mode nor
loading/resetting the sidecar migrates the save layout. It is not a Steam save or
save-chunk field. Missing/unrecognized preferences are read as CPU Only and are not
rewritten. This menu is Windows-only. Neither choice changes Graphics Quality,
Render Resolution, FPS settings, input, or save progression. Driver/compositor,
monitor, and the existing software renderer still limit observable frame rate.

CPU letterboxing keeps the same nearest-neighbor scaling. The black bars in the
private GDI buffer only need repainting when the output size or image rectangle
changes; the viewport is fully refreshed every frame. Native 1:1 takes the
unchanged direct path. If the compatible letterbox buffer cannot be allocated or
presented, Win32 attempts to draw the bars and image straight to its window
rather than leaving the previous frame visible.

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

`bench_present_paths_native.c` compares the old and current GDI presentation
paths on a private Windows desktop with both an exact RGB framebuffer check
and interleaved A/B timing. It also forces a bitmap allocation failure and
checks the actual window pixels before and after recovery. This timing excludes
scene rendering, input and monitor scanout.
