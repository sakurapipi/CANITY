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

## Local artwork restoration (Windows)

This candidate preserves the 2.53 runtime mesh format, skeleton identifiers,
actor scales, collision and gameplay. `ClassicFigures.py` replaces the
organic, spiky template with authored silhouettes extrapolated from the
actual v2.5.2 sprite routines (`Hunter`, `LightCreature`, `Collector`,
`Scavenger`, `Warden`, `Spider`, `Mimic`) and v2.5.1
`BakeMonsterParasite`. These were independent, posed 2D illustrations;
the new models are not billboards, extruded sprites or edits to combat.

- Three blind hunters: standard, compact/wide and long-necked, with stitched
  ocular marks. Photophage: bright paired optics and upper-tier additional
  lenses. Gleaner: broad asymmetric salvage dish, not a generic backpack.
  Rummager: narrow hanging robe and banded visor. Gatekeeper: wide pleats,
  crested helmet, luminous carried staff. Loom: segmented abdomen and four
  pairs of bent legs. Siphon: segmented soft body, radial sucker, short
  bristles rather than spider legs. Angry Latch: hinged slatted lid, paired
  dull-red lamps, mouth and lockwork. Dormant chests remain in the prop lane.
- Intact plates in stages I/II give way to broken metal, open cage and loose
  cables in III/IV. Lamps retain state tags (including Warden/Rummager).
- The shipped 40-mesh pack also generates a 40-plate, transparent, indexed
  **128×128** dossier strip. The nine monster forms with existing codex
  records read their actual models in 36 tier portraits; the tenth (Siphon)
  is included in the asset but this change does not invent a new codex record.
  Unknown-entry and old paper/archive layout are untouched. If a web build
  or diagnostic has no Windows resource, it still uses the classic sprite.
- Rebuild `ArtSource/Depth.py` with Blender 4.5 first, then
  `python ArtSource/BakeDossier.py` (NumPy, Pillow), then the normal build.
  Inspect all 40 new portraits with `--sheet out.png`. Run
  `tests/test_volume_gallery.c` for the actual 40×2 renderer matrix and
  `tests/test_classic_dossier_native.c` to validate all existing entries
  against the shipped archive pixels. Packaged native data: resources 253
  (triangles) and 254 (plates). The full `.blend` library and 40 standalone
  individual Blender scenes remain editable.

## Third local pass: decay belongs to the material

`MaterialDecay.py` adds original, articulated tissue, textile, reed, mineral, optic, wood and chitin failure recipes for tiers II-IV. The active eyes, lantern and other gameplay tags are retained, not recolored. The ten existing editable tier-I scenes remain untouched even during a normal rebuild; set `CANITY_REBUILD_BASE_SCENES=1` only when intentionally reconstructing them. Regenerate the production meshes and dossier in the existing order above. See [the material, visual and performance acceptance notes](../docs/LOCAL-HORROR3-MATERIAL-DECAY.md) for the limits and lighting checks.
