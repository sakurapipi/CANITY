# CANITY 2.6 · Connection

[简体中文](README.zh-CN.md) · [English](README.en.md) · [双语 / Bilingual](README.md)

## Download & play

- [Windows x64](https://github.com/sakurapipi/CANITY/releases/download/v2.6.0/CANITY_v2.6.0_win64.zip): extract the archive and run **CANITY.exe**. The game displays **2.6.0 Connection**.
- [Offline single-file web build](https://github.com/sakurapipi/CANITY/releases/download/v2.6.0/CANITY_v2.6.0_web_single.html): open it in a desktop browser for single-player. The [web ZIP](https://github.com/sakurapipi/CANITY/releases/download/v2.6.0/CANITY_v2.6.0_web.zip) includes the same HTML and license notices.
- [Release notes, all downloads & SHA-256 manifest](https://github.com/sakurapipi/CANITY/releases/tag/v2.6.0) · [Tagged source](https://github.com/sakurapipi/CANITY/tree/v2.6.0)

Explore layered rooms, wall-recessed facilities and airlock stations. Windows supports CPU and Direct3D 11 Combine rendering. **Single-player is the official release; native co-op is beta.** Matching clients can host and join from the LAN lobby. Cross-router rooms need an operator-provided HTTPS signaling directory plus STUN/TURN. No live matchmaking service or Steam invitations ship with the game. Multi-process checks on one PC do not establish real-world WAN compatibility.

Back up existing saves. This release retains its tested save directory: `%LOCALAPPDATA%\CANITY-2.60-Final5`.

<details>
<summary>历史画面与玩法手册 / Archived illustrated guide (v2.5.5)</summary>

<div align="center">

<a id="readme-top"></a>

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/assets/hero-dark.svg">
  <source media="(prefers-color-scheme: light)" srcset="docs/assets/hero-light.svg">
  <img alt="CANITY v2.5.5 — Pure C99 First-Person 3D Horror Roguelike Engine" src="docs/assets/hero-dark.svg" width="100%">
</picture>

<br/>

<h1>C A N I T Y</h1>

<p>
  <strong>Zero external game engines. Pure C99. Pure dread.</strong><br/>
  First-person 3D horror roguelike built from scratch in <strong>165 C99 source files</strong> — <strong>CPU Only</strong> (<code>4.0 ms</code>) &amp; <strong>Direct3D 11 GPU Combine</strong>, <strong>40 evolving 3D hunters</strong>, <strong>7 decaying wall architectures</strong>, <strong>7 room soundscapes</strong>, and single-file WebAssembly play.
</p>

<p>
  <a href="https://github.com/sakurapipi/CANITY/releases/tag/v2.5.5"><img src="https://img.shields.io/badge/release-v2.5.5%20Final-8dc9ed?style=flat-square&logo=github&labelColor=0f172a" alt="Release v2.5.5 Final"></a>
  <a href="https://github.com/sakurapipi/CANITY/actions"><img src="https://img.shields.io/badge/CI-272%20stages%20passing-10b981?style=flat-square&logo=githubactions&logoColor=white" alt="CI 272 Stages Passing"></a>
  <img src="https://img.shields.io/badge/C99-165%20source%20files-3b82f6?style=flat-square&logo=c&logoColor=white" alt="Pure C99">
  <img src="https://img.shields.io/badge/platform-Win64%20%2B%20WebAssembly-6366f1?style=flat-square" alt="Win64 and WebAssembly">
  <a href="LICENSE"><img src="https://img.shields.io/badge/license-MITNC--1.0-334155?style=flat-square" alt="MIT + NO CLAUDE License"></a>
</p>

<p>
  <sub>
    <strong>English</strong> ·
    <a href="README.md">Bilingual Home</a> ·
    <a href="README.zh-CN.md">简体中文</a> ·
    <a href="docs/RELEASE-v2.5.5.md">v2.5.5 Notes</a> ·
    <a href="docs/HORROR3_ENVIRONMENT.md">7 Room Architectures</a>
  </sub>
</p>

<p>
  <a href="https://github.com/sakurapipi/CANITY/releases/download/v2.5.5/CANITY_v2.5.5_win64.zip"><img src="https://img.shields.io/badge/Download%20Win64%20(v2.5.5)-0ea5e9?style=for-the-badge&logo=windows11&logoColor=white" height="36" alt="Download Windows x64 v2.5.5"></a>&nbsp;
  <a href="https://github.com/sakurapipi/CANITY/releases/download/v2.5.5/CANITY_v2.5.5_web_single.html"><img src="https://img.shields.io/badge/Play%20Single--File%20HTML-6366f1?style=for-the-badge" height="36" alt="Download Single-File Web v2.5.5"></a>
</p>

</div>

---

**No Unity. No Unreal. No Godot.** Every wall, dynamic flashlight shadow, procedural floor, sound-driven hunter state machine, three-band sanity soundscape, embedded CJK bitmap font, and transactional `v47` save is written from scratch in pure C99 (+ HLSL for optional Direct3D 11 acceleration).

## Quick Play (`v2.5.5 Final`)

- **Windows x64 (`CANITY_v2.5.5_win64.zip`)**: Extract with `music/` intact and run `canity.exe` to continue `v47` saves, or use `GPU Combine 启动.cmd` / `纯CPU启动.cmd` for the isolated preview profile.
- **Browser (`CANITY_v2.5.5_web_single.html`)**: Double-click to play offline (click the canvas to enable audio), or host `CANITY_v2.5.5_web.zip` with `python -m http.server 8080`.
- **Controls**: `WASD` Move · `Mouse / Right Stick` Look (±80°, `Home` recenter) · `Mouse Wheel` Switch throwables (14 icons) · `F` Flashlight · `R` Charge · `Shift` Sprint · `E` Interact · `G` Wrench · `1 / Space` Next floor · `2` Extract · `Space` (in hideout) Rhythm calibration (`Q/W/E/R`).

## Dual Rendering Modes (Windows x64)

- **CPU Only**: Multithreaded pure C99 software 3D rasterizer (`4.0 ms` maze @ 1280×720, zero GPU required).
- **CPU + GPU Combine**: Direct3D 11 GPU renders 3D scenes, decaying walls, depth occlusion, and dynamic shadows while the CPU runs simulation, post-FX, and HUD compositing (auto-falls back to `CPU Only` if D3D11 is unavailable).
- **Switch anytime**: In-game via `Settings → Display → Presentation Mode` (`CPU Only` / `GPU Combine`), via bundled `纯CPU启动.cmd` / `GPU Combine 启动.cmd`, or by setting `CANITY_DEPTH_MODE=cpu|combine`.

## Live Captures &amp; Engine Benchmark

<div align="center">
  <img src="docs/assets/gameplay-preview.jpg" alt="CANITY v2.5.4 native D3D11 Rust Plant corridor capture" width="96%">
  <br/>
  <sub>CANITY v2.5.4 (D3D11 GPU Combine) — Rust Plant leaking-pipe corridor, damp floor reflections, 3D wrench &amp; wheel-switchable throwable icons.</sub>
</div>

<br/>

<div align="center">
  <img src="docs/assets/showcase-gallery.jpg" alt="CANITY v2.5.4 2x2 showcase gallery" width="96%">
  <br/>
  <sub>Vaulted 3D corridor · Prologue Sector B-17 · 51-node Three-Path Skill Web · Risk &amp; Threat Hub (Tiers I–IV).</sub>
</div>

<br/>

<div align="center">
<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/assets/engine-dark.svg">
  <source media="(prefers-color-scheme: light)" srcset="docs/assets/engine-light.svg">
  <img alt="CANITY v2.5.5 Pure C99 Architecture, Sanity Soundscapes and CPU Benchmark" src="docs/assets/engine-dark.svg" width="100%">
</picture>
</div>

## What's New in v2.5.5

The new wrist meter scans a **9×9** area centred on your tile. Locked chests take priority. After unlocking, the needle moves to the next nearby chest and disappears when none remain. Hiding silently clears the routine message, while witnesses still trigger a warning.

Windows adds adaptive display sizing, damaged lights, improved scaling and revised tool models. [Full notes](docs/RELEASE-v2.5.5.md)

## Build from Source

```powershell
python -X utf8 tools/build_sources.py --check
python -X utf8 tools/build_validate.py
```

## License

MIT + NO CLAUDE License (**MITNC-1.0**). See [LICENSE](LICENSE) for full terms.

</details>
