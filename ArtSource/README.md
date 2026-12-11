# CANITY Depth

The game embeds res/depth.c3v as Windows resource 253. The source generator is Depth.py. It builds Depth.blend and 40 standalone scenes under Variants. Each scene contains the joint-local meshes, pivots and material metadata for one variant. The C99 renderer animates them at runtime.

## Rebuild

Run from the repository root with Blender 4.5, Python 3, GCC and windres available. Regenerating the library overwrites generated art. Keep hand edits in separate files.

```powershell
blender -b --factory-startup --python-exit-code 1 --python ArtSource/Depth.py
python tools/build_volume_shader.py
python tools/build_validate.py --build-only
```

Copy canity_verify.exe as canity.exe alongside music, the two .cmd files in tools/launch-depth, LICENSE, third_party/minimp3/minimp3-LICENSE.txt and docs/DEPTH-2.5.3.md. Precompiled shader arrays and exported meshes are checked in. Only the third command is needed for an ordinary Windows rebuild.

## Native visual tests

Use a fresh temporary data directory with depth-test in its name. The probes write local preferences, PPM frames and synthetic game data. A D3D11 hardware device is required for the GPU assertions. The gallery compiles the renderer directly to access private draw routines.

```powershell
$root = (Get-Location).Path
$qa = New-Item -ItemType Directory (Join-Path $root ("work/depth-test-" + [guid]::NewGuid()))
$env:CANITY_DATA_DIR = $qa.FullName
$env:CANITY_DATA_DIR_AUTO = "0"
$env:CANITY_DEPTH_MODE = "combine"
$env:CANITY_GPU_WALL_TEST_LOG = "1"
foreach ($test in "native","gallery") {
    $objects = Get-ChildItem work/codex-build/src_*.o | Where-Object { $test -eq "native" -or $_.Name -ne "src_render.c.o" } | ForEach-Object { $_.FullName }
    $exe = Join-Path $qa.FullName "$test.exe"
    gcc -std=c99 -O2 -Iinclude -Wall -Wextra -Werror "tests/test_volume_$test.c" @objects res/canity_res.o '-Wl,--wrap=PlatShowCursor,--wrap=PlatSetCapture,--wrap=PlatSetCursorPos' -lgdi32 -luser32 -lwinmm -o $exe
    if ($LASTEXITCODE) { throw "build failed" }
    Push-Location $qa.FullName
    try {
        & $exe
        if ($LASTEXITCODE) { throw "probe failed" }
    } finally { Pop-Location }
}
```

Gallery names follow actor-{backend}-{tier}-{model}.ppm. Backend 0 uses Combine, 1 uses CPU. Tiers 0–3 follow the four committed threat stages. Models 0–9 follow Listener, Choir, Needle, Photophage, Gleaner, Rummager, Gatekeeper, Loom, Siphon and Latch. Timing in the native probe measures a single static scene without window presentation or simulation.
