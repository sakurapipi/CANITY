# CANITY 2.5.6 Chinese glyph correction

The RC6 desktop playtest reported white squares in Chinese (e.g. the correct-position dial feedback and throwable hints). The supplied screenshot of the dial was inspected. Its two square positions exactly matched missing U+9752 and U+6846 in the pre-fix lookup index. This is not an encoding failure: the source and canonical glossary contained correct UTF-8 bytes, but the raster atlas had not been regenerated for the new vocabulary.

Baseline 7885b585: authored requirement = **1,303** non-ASCII code points; the actual CJK lookup index only contained **1,217**. The missing 86 code points span monster descriptions, environment, room hints, tactical objects, campaign, tools and HUD. We checked the installed, licensed Noto Sans SC cmap and baked every missing glyph at 12, 24, 36 and 48 pixels. The old 1217 glyphs are bit-for-bit unchanged at all four sizes. Result: **1303/1303**, **5,212 size-specific bitmap entries**, **0 empty glyphs**. No TTF was added or changed.

The shared gate now checks actual lookup indices, unique sorted entries, complete and bounded bitmap row data, and nonempty ink for every size. It extracts all UTF-8 non-ASCII C string literals from src/include, including .inc files, adjacent literals and byte/universal escapes, plus canonical glossary translations and documented punctuation. This covers authored dynamic format fragments; it does not claim coverage of arbitrary external user text or browser DOM fonts. Both native and Web build entry points fail before compiling if the requirement is not met. The maintained generator preserves established bitmaps and does not bake unavailable cmap characters as tofu boxes.

The dial hint was clarified without changing feedback mechanics. The six level modifiers use Chinese glossary translations in Chinese mode, preserving the English strings for English mode. No gameplay values, saves, engine or rendering semantics were changed.

## Production framebuffer checks

Offscreen actual Windows renderer, 1280x720, isolated new save, deterministic floor 2 seed31. Compiled only the three changed production units (atlas, lockbox and localized glossary owner) with same flags, and linked the remaining 172 production objects from the matching pre-fix cache. Wrapped CjkRows to count the actual glyph requests. Six lock types, five tactical wheel categories and current smoke item HUD each rendered through RenderFrame.

| Path | Before | After |
|---|---:|---:|
| Chinese CPU | 552 bitmap lookups / 4 missing (exit 1) | 560 / 0 (exit 0) |
| Chinese hardware GPU Combine (route 2) | not sampled | 560 / 0 (exit 0) |
| English CPU | not sampled | 0 CJK lookups / 0 missing (exit 0) |

The production dial rendered two missing glyphs exactly as on the user's screenshot; smoke HUD requested the absent U+853D twice. The before/after frames show the restored text. The screen also exposed the unexplained English level-effect caption, now translated.

- [Actual dial before/after](rc4-room-evidence/cjk-lock-before-after.jpg)
- [Actual smoke caption and level modifier before/after](rc4-room-evidence/cjk-hud-before-after.jpg)
- [Real hardware Combine item group](rc4-room-evidence/cjk-combine-items.jpg)

These native receipts are a focused examination of the CJK patch combined with the frozen 7885 source objects. All authored strings meet source coverage; not every game page was manually re-enacted. The final integrated candidate Web WASM still needs its own browser screenshot; it uses the same atlas and blocking build gate.

## Reproduce

- `python -X utf8 l10n/cjk_coverage.py`: 1303/1303, 0 missing/empty.
- `python tests/test_cjk_coverage.py`: lexical and active atlas contract tests.
- After a same-checkout native build: `python tools/run_cjk_overlay_native.py` using matching work/codex-build. Each rendering case uses a new isolated profile and no visible window. The actual bitmap requests and PPM captures are logged in work/cjk-ui-retest.
