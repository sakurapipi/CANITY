<div align="center">

<a id="readme-top"></a>

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/assets/hero-dark.svg">
  <source media="(prefers-color-scheme: light)" srcset="docs/assets/hero-light.svg">
  <img alt="CANITY — Pure C99 First-Person 3D Horror Roguelike Engine" src="docs/assets/hero-dark.svg" width="100%">
</picture>

<br/>

<h1>C A N I T Y</h1>

<p>
  <strong>Zero external game engines. Pure C99. Pure dread.</strong><br/>
  A first-person 3D horror roguelike built from scratch in <strong>165 C99 source files</strong> — Direct3D 11 hybrid rendering, multithreaded CPU software 3D, <strong>40 evolving 3D hunters</strong>, and single-file WebAssembly play.
</p>

<p>
  <a href="https://github.com/sakurapipi/CANITY/releases/latest"><img src="https://img.shields.io/badge/release-v2.5.4%20Final-8dc9ed?style=flat-square&logo=github&labelColor=0f172a" alt="Release v2.5.4 Final"></a>
  <a href="https://github.com/sakurapipi/CANITY/actions/workflows/ci.yml"><img src="https://github.com/sakurapipi/CANITY/actions/workflows/ci.yml/badge.svg?branch=main" alt="CANITY CI"></a>
  <img src="https://img.shields.io/badge/C99-165%20source%20files-3b82f6?style=flat-square&logo=c&logoColor=white" alt="Pure C99">
  <img src="https://img.shields.io/badge/platform-Win64%20%2B%20WebAssembly-6366f1?style=flat-square" alt="Win64 and WebAssembly">
  <a href="LICENSE"><img src="https://img.shields.io/badge/license-MITNC--1.0-334155?style=flat-square" alt="MIT + NO CLAUDE License"></a>
</p>

<p>
  <sub>
    <strong>English</strong> ·
    <a href="README.md">Bilingual Home</a> ·
    <a href="README.zh-CN.md">简体中文</a> ·
    <a href="docs/RELEASE-v2.5.4.md">v2.5.4 Notes</a> ·
    <a href="docs/DEPTH-2.5.3.md">Depth 3D Guide</a>
  </sub>
</p>

<p>
  <a href="https://github.com/sakurapipi/CANITY/releases/download/v2.5.4/CANITY_v2.5.4_win64.zip"><img src="https://img.shields.io/badge/Download%20Win64%20(v2.5.4)-0ea5e9?style=for-the-badge&logo=windows11&logoColor=white" height="36" alt="Download Windows x64"></a>&nbsp;
  <a href="https://github.com/sakurapipi/CANITY/releases/download/v2.5.4/CANITY_v2.5.4_web_single.html"><img src="https://img.shields.io/badge/Play%20Single--File%20HTML-6366f1?style=for-the-badge" height="36" alt="Download Single-File Web"></a>
</p>

</div>

---

**No Unity. No Unreal. No Godot.** Every wall, dynamic flashlight shadow, procedural floor, sound-driven hunter state machine, embedded CJK bitmap font, and transactional `v47` save is written from scratch in pure C99 (+ HLSL for optional Direct3D 11 acceleration).

## What changed in 2.54

The title screen plays the exploration minigame theme. At 60% sanity or higher, the recording continues into the facility. Below 60%, listen for the sound of the room you enter. Below 30%, the crisis track and ringing take over.

- Hearing and light hunters keep their distinct laughs at **20% less gain** than the last local build. Footsteps and music keep their own volume settings.
- Scroll the mouse wheel to select a throwable. The lower-right rack shows your selection, count and available neighbours. You can throw as soon as the selection changes.
- On Windows, look for torn portraits, split ice and breathing walls. The 30 higher-tier creature models have clearer silhouettes. Lock panels now have physical dials, faders and gauges.

[Full notes and save compatibility](docs/RELEASE-v2.5.4.md)

## Quick Play

- **Windows x64 (`CANITY_v2.5.4_win64.zip`)**: Extract with `music/` intact and run `canity.exe` (or `GPU Combine 启动.cmd` / `纯CPU启动.cmd` for an isolated profile). Uses Direct3D 11 GPU Combine by default with automatic multithreaded CPU 3D fallback.
- **Browser (`CANITY_v2.5.4_web_single.html`)**: Double-click to play offline immediately, or host `CANITY_v2.5.4_web.zip` with `python -m http.server 8080`.
- **Controls**: `WASD` Move · `Mouse / Right Stick` Look (±80°, `Home` recenter) · `F` Flashlight · `R` Charge · `Shift` Sprint · `E` Interact · `G` Wrench · `1 / Space` Next floor · `2` Extract · `Space` (in hideout) Rhythm calibration (`Q/W/E/R`).

## Dual Rendering Modes (Windows x64)

- **CPU Only**: Multithreaded pure C99 software 3D rasterizer (parallel triangles, dynamic flashlight shadow map & scaling; v2.5.3 baseline `4.0 ms` maze @ 1280×720, zero GPU required).
- **CPU + GPU Combine**: Direct3D 11 GPU renders 3D scenes, depth occlusion, and dynamic shadows while the CPU handles simulation, post-FX, and UI compositing (auto-falls back to `CPU Only` when D3D11 is unavailable).
- **Switch anytime**: In-game via `Settings → Display → Presentation Mode` (`CPU Only` / `GPU Combine`), via bundled `纯CPU启动.cmd` / `GPU Combine 启动.cmd`, or by setting `CANITY_DEPTH_MODE=cpu|combine`.

## Gameplay &amp; Architecture

<div align="center">
  <img src="docs/assets/gameplay-preview.png" alt="CANITY v2.5.3 gameplay screenshot" width="96%">
  <br/>
  <sub>CANITY v2.5.3 Prologue Sector B-17 — procedural corridor, wrench, flashlight, sanity &amp; live threat tier HUD.</sub>
</div>

<br/>

<div align="center">
<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/assets/engine-dark.svg">
  <source media="(prefers-color-scheme: light)" srcset="docs/assets/engine-light.svg">
  <img alt="CANITY Zero-Engine Pure C99 Architecture and CPU Benchmark" src="docs/assets/engine-dark.svg" width="100%">
</picture>
</div>

## Hunters, Progression &amp; Modes

- **40 Evolving 3D Hunters**: 10 archetypes across 4 threat tiers (**Cold Blue → Blue Violet → Amber → Blood Red**) governed by sound, light, webs, gold, time, motion, and crate-mimic rules.
- **51-Node Skill Tree &amp; Economy**: Ghost, Predator, and Counter-strike branches powered by banked gold; in-run hideout shop, debt vaults, and rhythm recovery minigame.
- **6 Modes**: Story Prologue (3 chapters), Classic, Endless, Campaign, Daily Challenge, and Training.

## Build from Source

```powershell
python -X utf8 tools/build_sources.py --check
python -X utf8 tools/build_validate.py
```

## License

MIT + NO CLAUDE License (**MITNC-1.0**). See [LICENSE](LICENSE) for full terms.
