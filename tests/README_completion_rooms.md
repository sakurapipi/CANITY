# 2.56 completion rooms / archive regression (actual renderer and input)

Prerequisites: Windows strict native build cache, Python/Pillow, Playwright
and a Chromium-family browser. The native runner verifies exact Git HEAD,
compile-profile hashes for every game object, and include digest before linking
to the installed product source. Run it only against an isolated candidate
worktree. No user save path, application window, real audio device, or remote
repository is touched. The resource file uses the existing candidate C3V and
shader, not a synthetic model. The browser serves a read-only existing dist on
an ephemeral loopback port and imports only the native test saves.

    python tools/run_completion_rooms.py --root . --out ./work/rooms-evidence --sha FULL_SHA --gpu 0
    python tools/run_completion_rooms.py --root . --out ./work/rooms-evidence --sha FULL_SHA --gpu 1
    python web/tests/test_completion_rooms.py --dist ./web/dist --out ./work/rooms-evidence --sha FULL_SHA --wasm WASM_SHA256 --browser chrome
    python web/tests/test_completion_rooms.py --dist ./web/dist --out ./work/rooms-evidence --sha FULL_SHA --wasm WASM_SHA256 --browser msedge

Use `--cache` if the exact native object profile is in a separate directory.
Use `--mode dense` or `--mode archive` for a focused replay. The native runner
adds the SHA prefix under the chosen evidence output. CPU emits the authentic
21 saves and both archive profiles, also used by the Web tests. Calibration
can use `OUT/SHA[:12]/dense-0/material0-kind2.sav`. Browser receipts and images
are grouped into `web-<browser>` subdirectories without overwriting each other.

The test programs depend on the existing `tests/rc4_room_walk_helpers.h`.
Native links the exact game objects, original resources, and existing Win32
libraries. Its four platform wrappers prevent cursor/focus interaction; archive
wrappers record actual production model, audio, and glyph results while calling
the real implementations. No test-themed production substitutions.

* Dense scene: 7 actual theme materials × embedded wall facility, intact
  container, hiding point. Verifies blind-alcove topology, actual LOS, current
  production interaction selection, and requested CPU or active Combine route.
  It is a representative scene matrix, not an exhaustive Cartesian product of
  every model type and every theme. Fixture activation and AI positions are
  controlled to isolate scene rendering.
* Archive: actual live encounter observer on a generated map, observed I and
  III with undiscovered IV refused, five encounters, recorded counter, actual
  pointer drag/wheel and mesh pixel change, warning/special unlock, audio
  offline PCM contribution and stop, actual glyph lookups, and isolated profile
  export. Controlled actor placement is not a continuous human playthrough.
* Web: authentic native save imports, each generated scene, menu-route archive
  in two locales, real pointer rotation and audio preview node start/stop,
  browser exceptions, and captured screenshots. Native proves exact observed
  tier permissions and mixer PCM; browser screenshot/JS evidence is not an
  acoustic or human subjective art rating.

The original isolated native run on 264648a passed 21 scene checks and 22
archive checks per language in each CPU/Combine route. Run against the final
source and resource hashes anew; earlier results cannot certify changed builds.
