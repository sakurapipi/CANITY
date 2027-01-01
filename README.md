# CANITY 2.6 · Connection

[简体中文](README.zh-CN.md) · [English](README.en.md) · [双语 / Bilingual](README.md)

## 下载与开局

- [Windows x64 正式包](https://github.com/sakurapipi/CANITY/releases/download/v2.6.0/CANITY_v2.6.0_win64.zip)：完整解压，运行 **CANITY.exe**。正式版的游戏内名称是 **2.6.0 Connection**。
- [离线网页版（单文件）](https://github.com/sakurapipi/CANITY/releases/download/v2.6.0/CANITY_v2.6.0_web_single.html)：用桌面浏览器打开即可单人游玩，无需安装。[网页 ZIP](https://github.com/sakurapipi/CANITY/releases/download/v2.6.0/CANITY_v2.6.0_web.zip) 包含相同的 HTML 和许可证。
- [发布说明、全部下载与 SHA-256 校验清单](https://github.com/sakurapipi/CANITY/releases/tag/v2.6.0) · [本版源码](https://github.com/sakurapipi/CANITY/tree/v2.6.0)

这一版把分层探索、嵌墙设施与气闸中转站连成完整路线，并在 Windows 增加合作房间。**单人正式发布，原生联机仍属测试功能。** 同版本可从局域网大厅建房、加入；没有默认上线的公网匹配服务器，不支持 Steam 邀请。跨路由器联机需要另行配置 HTTPS 信令目录及 STUN/TURN，尚未完成真实异地双机验收。

升级前备份旧存档。本版沿用独立的 `%LOCALAPPDATA%\CANITY-2.60-Final5`，不要拿新版存档覆盖旧档。

## Download & play

- [Windows x64](https://github.com/sakurapipi/CANITY/releases/download/v2.6.0/CANITY_v2.6.0_win64.zip): extract the archive and run **CANITY.exe**. The game displays **2.6.0 Connection**.
- [Offline single-file web build](https://github.com/sakurapipi/CANITY/releases/download/v2.6.0/CANITY_v2.6.0_web_single.html): open it in a desktop browser for single-player. The [web ZIP](https://github.com/sakurapipi/CANITY/releases/download/v2.6.0/CANITY_v2.6.0_web.zip) includes the same HTML and license notices.
- [Release notes, all downloads & SHA-256 manifest](https://github.com/sakurapipi/CANITY/releases/tag/v2.6.0) · [Tagged source](https://github.com/sakurapipi/CANITY/tree/v2.6.0)

Explore layered rooms, wall-recessed facilities and airlock stations. Windows supports CPU and Direct3D 11 Combine rendering. **Single-player is the official release; native co-op is beta.** Matching clients can host and join from the LAN lobby. Cross-router rooms need an operator-provided HTTPS signaling directory plus STUN/TURN. No live matchmaking service or Steam invitations ship with the game. Multi-process checks on one PC do not establish real-world WAN compatibility.

Back up existing saves. This release retains its tested save directory: `%LOCALAPPDATA%\CANITY-2.60-Final5`.

<details>
<summary>历史画面与玩法手册 / Archived illustrated guide (v2.5.9)</summary>

<div align="center">

<a id="readme-top"></a>

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/assets/hero-dark.svg">
  <source media="(prefers-color-scheme: light)" srcset="docs/assets/hero-light.svg">
  <img alt="CANITY v2.5.9 — Pure C99 First-Person 3D Horror Roguelike Engine" src="docs/assets/hero-dark.svg" width="100%">
</picture>

<br/>

<h1>C A N I T Y</h1>

<p>
  <strong>Zero external game engines. Pure C99. Pure dread.</strong><br/>
  A first-person 3D horror roguelike built from scratch in <strong>186 C99 source files</strong> — <strong>CPU Only</strong> &amp; <strong>Direct3D 11 GPU Combine</strong> rendering, <strong>7 hunters across 4 threat tiers</strong>, <strong>7 decaying wall architectures</strong>, <strong>7 sanity-driven room soundscapes</strong>, and single-file WebAssembly play.
</p>

<p>
  <a href="https://github.com/sakurapipi/CANITY/releases/tag/v2.5.9"><img src="https://img.shields.io/badge/release-v2.5.9%20Final-8dc9ed?style=flat-square&logo=github&labelColor=0f172a" alt="Release v2.5.9 Final"></a>
  <a href="https://github.com/sakurapipi/CANITY/actions"><img src="https://img.shields.io/badge/CI-workflows-10b981?style=flat-square&logo=githubactions&logoColor=white" alt="CI workflows"></a>
  <img src="https://img.shields.io/badge/C99-186%20source%20files-3b82f6?style=flat-square&logo=c&logoColor=white" alt="Pure C99">
  <img src="https://img.shields.io/badge/platform-Win64%20%2B%20WebAssembly-6366f1?style=flat-square" alt="Win64 and WebAssembly">
  <a href="LICENSE"><img src="https://img.shields.io/badge/license-MITNC--1.0-334155?style=flat-square" alt="MIT + NO CLAUDE License"></a>
</p>

<p>
  <sub>
    <strong>English</strong> ·
    <a href="#简体中文">简体中文</a> ·
    <a href="README.en.md">English Only</a> ·
    <a href="README.zh-CN.md">中文独立页</a> ·
    <a href="docs/RELEASE-v2.5.9.md">v2.5.9 Notes</a> ·
    <a href="docs/HORROR3_ENVIRONMENT.md">7 Room Architectures</a>
  </sub>
</p>

<p>
  <a href="https://github.com/sakurapipi/CANITY/releases/download/v2.5.9/CANITY_v2.5.9_win64.zip"><img src="https://img.shields.io/badge/Download%20Win64%20(v2.5.9)-0ea5e9?style=for-the-badge&logo=windows11&logoColor=white" height="36" alt="Download Windows x64 v2.5.9"></a>&nbsp;
  <a href="https://github.com/sakurapipi/CANITY/releases/download/v2.5.9/CANITY_v2.5.9_web_single.html"><img src="https://img.shields.io/badge/Play%20Single--File%20HTML-6366f1?style=for-the-badge" height="36" alt="Download Single-File Web v2.5.9"></a>&nbsp;
  <a href="#build-from-source"><img src="https://img.shields.io/badge/Build%20in%20Pure%20C99-0f172a?style=for-the-badge&logo=c&logoColor=white" height="36" alt="Build from Source"></a>
</p>

</div>

---

<a id="english"></a>

**No Unity. No Unreal. No Godot.** Every fractured wall, wet corridor reflection, dynamic flashlight shadow, procedural floor, sound-driven hunter state machine, three-band sanity soundscape, embedded CJK bitmap font, and transactional `v50` save is engineered from scratch in C99 (+ HLSL for optional Direct3D 11 acceleration).

**Play anywhere, with no catch.** Extract a Windows x64 archive for the complete 3D experience, or open a self-contained single-file HTML build in your browser — no launcher, no account, no telemetry.

## Quick Play (`v2.5.9 Final`)

<table dir="ltr">
<tr>
  <td width="33%" align="center" valign="top">
    <strong>Windows x64 (Full 3D)</strong><br/>
    <code>CPU Only + D3D11 Combine</code>
    <p>28 hunter behavior profiles, 7 decaying wall treatments, 7 room soundscapes &amp; look.</p>
    <a href="https://github.com/sakurapipi/CANITY/releases/download/v2.5.9/CANITY_v2.5.9_win64.zip"><strong>Download win64.zip →</strong></a>
  </td>
  <td width="33%" align="center" valign="top">
    <strong>Single-File Web (Offline)</strong><br/>
    <code>Emscripten WebAssembly</code>
    <p>One standalone HTML file with classic renderer, audio (click to enable), and save import/export.</p>
    <a href="https://github.com/sakurapipi/CANITY/releases/download/v2.5.9/CANITY_v2.5.9_web_single.html"><strong>Download single.html →</strong></a>
  </td>
  <td width="33%" align="center" valign="top">
    <strong>Static Web Host</strong><br/>
    <code>CANITY_v2.5.9_web.zip</code>
    <p>Deploy on any static server or preview locally via <code>python -m http.server 8080</code>.</p>
    <a href="https://github.com/sakurapipi/CANITY/releases/tag/v2.5.9"><strong>All v2.5.9 Assets →</strong></a>
  </td>
</tr>
</table>

> [!TIP]
> **New in v2.5.9** Airlock pursuit now shows a wake timer. Hold L for floor guidance or charge the wrench until its arc turns gold. Three starter skills cost 400G each.

**Controls:** `WASD` Move · `Mouse / Right Stick` Look (`Home` recenter) · `Mouse Wheel` Switch throwables (14 icons) · `F` Flashlight · `R` Recharge · `Shift` Sprint · `E` Interact · `G` Wrench · `1 / Space` Descend · `2` Extract · `Space` (in hideout) Rhythm Calibration (`Q/W/E/R`)

<p>
  <em>Love handcrafted C99 game engines? Join our stargazers:</em>&nbsp;
  <a href="https://github.com/sakurapipi/CANITY/stargazers"><img src="https://img.shields.io/github/stars/sakurapipi/CANITY?style=social" alt="Star CANITY on GitHub"></a>
</p>

---

## Inside the Facility (`v2.5.4` Native D3D11 Captures)

<div align="center">
  <img src="docs/assets/gameplay-preview.jpg" alt="CANITY v2.5.4 native Direct3D 11 first-person screenshot inside the Rust Plant corridor with leaking pipes, damp floor reflections, 3D industrial wrench, flare, and throwable icon bar" width="96%">
  <br/>
  <sub>Real Windows x64 capture from CANITY v2.5.4 (Direct3D 11 GPU Combine): Rust Plant leaking-pipe walls, hanging ceiling cables, damp floor specular highlights, 3D wrench &amp; flare viewmodels, and the new wheel-switchable throwable icon bar.</sub>
</div>

<br/>

<div align="center">
  <img src="docs/assets/showcase-gallery.jpg" alt="CANITY v2.5.4 2x2 showcase gallery featuring 3D vaulted corridor, Prologue Sector B-17 switches, 51-node Three-Path Skill Web, and Risk & Threat Hub" width="96%">
  <br/>
  <sub>Captured live on Windows x64: vaulted masonry corridor &amp; throwable icons · Prologue Sector B-17 3D switches · 51-node Three-Path Skill Web · Risk &amp; Threat Hub with Tiers I–IV forecast.</sub>
</div>

---

## Dual Rendering Modes (Windows x64)

CANITY v2.5.9 ships with **two selectable 3D rendering paths** sharing the exact same 40 hunter models, 7 decaying wall treatments, dynamic flashlight shadows, and vertical camera:

| Mode | Architecture Split | Best For |
|---|---|---|
| **CPU Only** (`纯 CPU 模式`) | Pure C99 multithreaded software 3D rasterizer — parallel triangle drawing, 384×384 flashlight depth shadow map, and scaling (`4.0 ms` maze @ 1280×720). | Integrated graphics, older laptops, VMs, or testing zero-GPU software 3D. |
| **CPU + GPU Combine** (`GPU Combine`) | **Direct3D 11 GPU** renders 3D meshes, worn materials, depth occlusion, and dynamic shadows; **CPU** runs simulation, post-FX, and HUD compositing. Auto-falls back to `CPU Only` if D3D11 is unavailable. | Dedicated GPUs &amp; modern Windows PCs for maximum clarity &amp; headroom. |

**Three ways to switch:**
1. **In-game menu:** `Settings → Display → Presentation Mode` → toggle **`CPU Only`** / **`GPU Combine`** (displays live active route status).
2. **Bundled launchers:** Double-click **`纯CPU启动.cmd`** or **`GPU Combine 启动.cmd`** (keeps separate `%LOCALAPPDATA%\CANITY-2.53-Local` preview profile; launch `canity.exe` directly to migrate supported older saves to v50).
3. **Environment variable:** Set `CANITY_DEPTH_MODE=cpu` or `CANITY_DEPTH_MODE=combine` before launching `canity.exe`.

---

## The Hunters &amp; Counterplay

Seven hunter types have four behavioral tiers each. Higher tiers can remember, investigate and intercept. The 40 embedded Blender models include legacy assets.

| Entity | Sense | Behavior | Survival Counter |
|---|:---:|---|---|
| **Sound Hunter** (`听声鬼`) | Sound | Blind — stalks straight toward the last noise it heard. | Walk quietly, or throw a decoy far away to misdirect it. |
| **Light Beast** (`追光鬼`) | Light | Fast — locks onto flashlight beams and active flares. | Cut your flashlight, duck into cover, or toss a flare away. |
| **Thread Spider** (`缚丝蛛`) | Web | Raises forelegs before firing a non-lethal restraining web. | Break line of sight during wind-up; a wrench hit banishes it for 30s. |
| **The Collector** (拾荒者) | Gold | Steals carried gold. | Separate stolen coins with the hook, then collect the dropped bag. |
| **The Scavenger** (清道夫) | Traces | Investigates prolonged hiding. | Change shelters and clear old traces before it commits. |
| **The Warden** (守门人) | Motion | Patrols after power returns. | Stand still and quiet. Watch for an opening or take cover before a scan. |
| **Mimic** (`宝箱怪`) | Trap | Disguised as a supply crate. **Cannot be killed.** | Reveal with Echo, flush with a wrench, break chase by hiding. |

---

## Deep Systems, 7 Rooms &amp; 4 Playable Roles

<table>
<tr><td width="28%"><b>7 Decaying Room Architectures</b></td><td>Each normal floor carries its own physical wall treatment and 30–79% sanity ambient soundscape: <strong>Resonance Well</strong> (leaking boiler pipes), <strong>Debt Vault</strong> (buckled steel), <strong>Overload Beacon</strong> (fractured ice), <strong>Vital Exchange</strong> (peeled ward enamel), <strong>Swap Gate</strong> (cracked masonry), <strong>Madness Covenant</strong> (torn gallery timber), and <strong>Borrowed Heart</strong> (pulsing organic ribs).</td></tr>
<tr><td><b>4 Playable Operators</b></td><td>Switch between <strong>00 Nameless Survivor</strong>, <strong>01 Technician Cheng Mo</strong>, <strong>02 Archivist Lin Cen</strong>, and <strong>03 Quarantine Guard Shen Yan</strong> — each with distinct stats and active survival abilities.</td></tr>
<tr><td><b>50-Node Three-Path Skill Web</b></td><td>Permanent meta-progression across <strong>Ghost</strong> (stealth), <strong>Predator</strong> (risk/reward), and <strong>Counter-strike</strong> (encounter reversal), funded by banked gold across runs.</td></tr>
<tr><td><b>14 Throwables &amp; 6 Lock Types</b></td><td>Scroll the mouse wheel to swap stocked throwables instantly from the new 14-icon HUD bar; tackle 6 redesigned mechanical/electrical lock panels or smash them with a charged throw.</td></tr>
<tr><td><b>Hideout Calibration &amp; Economy</b></td><td>Press <code>Space</code> inside a locker to pause passive sanity &amp; battery drain and play <code>Q/W/E/R</code> rhythm calibration (up to 90 bonus coins/floor). Balance carried gold in the <strong>Risk &amp; Threat Hub</strong> to scale loot vs. starting threat tier.</td></tr>
<tr><td><b>6 Playable Modes</b></td><td><strong>Story Prologue</strong> (3 chapters), <strong>Classic</strong>, <strong>Endless</strong>, <strong>Campaign</strong>, <strong>Daily Challenge</strong>, and <strong>Training</strong> (7-station arena + free practice hall).</td></tr>
</table>

---

## Pure C99 Engine Architecture, Soundscapes &amp; Benchmark

<div align="center">
<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/assets/engine-dark.svg">
  <source media="(prefers-color-scheme: light)" srcset="docs/assets/engine-light.svg">
  <img alt="CANITY v2.5.5 Pure C99 Architecture, Sanity Soundscapes and Multithreaded CPU Benchmark" src="docs/assets/engine-dark.svg" width="100%">
</picture>
<br/>
<sub>CPU-MT Render3D benchmark measured on Windows (Intel Core i7-13620H, 1280×720 output, 960×540 scene, 384×384 shadow map, 60 frames/scene, Render3D only; identical pixel sample hashes). v2.5.4 CI passes 272 automated stages + 78 native music checks + 428 tier display checks.</sub>
</div>

---

<a id="build-from-source"></a>

<details>
<summary><strong>Build from Source, Art Pipeline, CI Gates &amp; Repository Layout</strong></summary>

### Build on Windows (MinGW-w64 GCC + Python 3.12)

Precompiled shader bytecode and embedded 3D meshes (`res/depth.c3v`) are checked into the repo — Blender is **not** required for an ordinary build:

```powershell
python -X utf8 tools/build_sources.py --check
python -X utf8 tools/build_validate.py

# Or build executable only
python -X utf8 tools/build_validate.py --build-only
```

### Regenerate 3D Models &amp; HLSL Shaders (Optional, Blender 4.5)

```powershell
blender -b --factory-startup --python-exit-code 1 --python ArtSource/Depth.py
python tools/build_volume_shader.py
python tools/build_validate.py --build-only
```

### Continuous Quality Gates

- `tools/build_sources.py --check` — exact source manifest verification (`179` C99 files).
- `tools/content_check.py` — validates bestiary rules, counterplay redlines, and all `51` skill tables.
- `tools/skill_layout_check.py` — asserts zero off-screen or overlapping skill web nodes.
- `tools/coupling_gate.py` &amp; `tools/budget_check.py` — enforces architectural coupling and commit-locality budgets.

### Repository Layout

```text
src/               186 C99 files (D3D11/CPU/Web renderers, decoupled audio, AI, v50 saves)
include/           Headers, UI semantic theme, bestiary & monster evolution contracts
ArtSource/         Blender 4.5 pipeline (Depth.py, HorrorMetamorphosis.py, MaterialDecay.py, 40 variants)
music/             Adaptive soundtrack & rhythm chart manifests
l10n/              EN / ZH-CN localization tables & embedded CJK bitmap font pipeline
web/               Emscripten WebAssembly shell & browser regression tests
tools/             Build validators, native environment/prop probes & CI checkers
docs/              Release notes (v2.4–v2.5.9), environment/props specs & visual assets
```

</details>

---

<br/>

<a id="简体中文"></a>

# 简体中文

<p>
  <sub>
    <a href="#readme-top">↑ Back to Top / 返回英文主篇</a> ·
    <a href="README.zh-CN.md">纯中文独立页</a> ·
    <a href="https://github.com/sakurapipi/CANITY/releases/tag/v2.5.9">下载 v2.5.9 正式版</a> ·
    <a href="docs/RELEASE-v2.5.9.md">v2.5.9 发布说明</a> ·
    <a href="docs/HORROR3_ENVIRONMENT.md">七大主题房间建筑说明</a>
  </sub>
</p>

> **零外部游戏引擎 · 纯 C99 从零手写 · 第一人称 3D 恐怖肉鸽逃生。**  
> **CANITY 2.59（《失序协议》）**由 **186 个纯 C99 源文件**构建，以**探索、声音、光线、理智与高风险撤离**为核心，在 Windows 上原生提供 **纯 CPU（多线程软光栅）** 与 **CPU + GPU Combine（Direct3D 11 混合渲染）** 双 3D 模式，拥有 **7 类猎手与 4 档行为变化**、**七类腐朽墙面**、**三段理智七房间动态声景**，并附带浏览器单文件 WebAssembly 版本即开即玩。

**纯本地、零门槛、零套路。** 不依赖 Unity / Unreal / Godot，无启动器、无账号、无遥测。解压 Windows 压缩包即享完整 3D 版，或双击单文件 HTML 在浏览器随时开局。

## 30 秒极速开玩（`v2.5.9 正式版`）

<table dir="ltr">
<tr>
  <td width="33%" align="center" valign="top">
    <strong>Windows x64 完整 3D 版</strong><br/>
    <code>纯 CPU + D3D11 GPU Combine</code>
    <p>七类猎手与四档行为、七类立体腐朽墙面、七房间环境音与 俯仰视角。</p>
    <a href="https://github.com/sakurapipi/CANITY/releases/download/v2.5.9/CANITY_v2.5.9_win64.zip"><strong>下载 win64.zip →</strong></a>
  </td>
  <td width="33%" align="center" valign="top">
    <strong>浏览器单文件 HTML（离线即玩）</strong><br/>
    <code>Emscripten WebAssembly</code>
    <p>单个 HTML 内置经典渲染、音效（首次点击画面启用）与存档导入导出，双击即玩。</p>
    <a href="https://github.com/sakurapipi/CANITY/releases/download/v2.5.9/CANITY_v2.5.9_web_single.html"><strong>下载 single.html →</strong></a>
  </td>
  <td width="33%" align="center" valign="top">
    <strong>静态网页部署包</strong><br/>
    <code>CANITY_v2.5.9_web.zip</code>
    <p>解压后运行 <code>python -m http.server 8080</code>，打开 <code>http://127.0.0.1:8080/</code>。</p>
    <a href="https://github.com/sakurapipi/CANITY/releases/tag/v2.5.9"><strong>查看全部 v2.5.9 产物 →</strong></a>
  </td>
</tr>
</table>

> [!NOTE]
> **v2.5.9** 气闸均压后有 6 秒脱身窗口。按住 L 看目标楼层，扳手蓄满时准星弧线变金。三条技能路线的入门首级各需 400G。

**核心键位：** `WASD` 移动 · `鼠标 / 右摇杆` 观察（上下 ，`Home` 回正）· `鼠标滚轮` 切换有库存投掷物 · `F` 手电筒 · `R` 充电 · `Shift` 冲刺 · `E` 交互 · `G` 扳手反击 · `1 / 空格` 深入下一层 · `2` 确认撤离 · 藏身点内 `空格` 节奏校准（`Q/W/E/R`）

## 双渲染模式：纯 CPU 与 CPU + GPU Combine（Windows x64）

CANITY v2.5.9 原生内置**两套可自由切换的 3D 渲染模式**，共享同一套 40 个猎手 3D 模型、七类立体腐朽墙面、动态手电阴影与 上下视角：

| 渲染模式 | 架构分工 | 适用场景 |
|---|---|---|
| **纯 CPU 模式** (`CPU Only`) | 纯 C99 多线程软件 3D 光栅化，并行绘制三角面、384×384 手电深度阴影与画面缩放（1280×720 迷宫平均 `4.0 ms`）。 | 核显、老电脑、虚拟机，或体验无独立显卡纯 CPU 3D 渲染。 |
| **CPU + GPU 混合模式** (`GPU Combine`) | **Direct3D 11 GPU** 负责立体网格、腐朽材质、深度遮挡与动态阴影；**CPU** 负责游戏逻辑、后期效果与界面合成；设备不支持时自动无缝回退至纯 CPU。 | 现代 Windows 电脑与独立显卡，画质细节与性能余量最佳。 |

**三种切换方式：**
1. **游戏内直接切换**：进入 **「设置 → 显示 → 画面输出」**，在 **`CPU Only`（仅用 CPU）** 与 **`GPU Combine`（GPU 画面合成）** 之间切换，面板会实时显示当前生效通道。
2. **双击附带启动脚本**：完整解压并保留 `music/` 文件夹；直接双击 `canity.exe` 沿用正式档并将兼容旧档迁移到 v50，或运行 **`纯CPU启动.cmd`** / **`GPU Combine 启动.cmd`**（共用独立目录 `%LOCALAPPDATA%\CANITY-2.53-Local`）。
3. **环境变量控制**：启动 `canity.exe` 前设置 `CANITY_DEPTH_MODE=cpu` 或 `CANITY_DEPTH_MODE=combine`。

## 猎手生态与求生反制

七类猎手各有四档行为。高档会记忆、调查和拦截。下表是入门建议，完整反制条件见游戏内收容档案。内置的 40 套模型包含历史资产。

| 异常实体 | 感知维度 | 行动规律 | 求生反制 |
|---|:---:|---|---|
| **听声鬼** (`Sound Hunter`) | 声音 | 双目失明，循着最后听到的声响逼近（带专属近身笑声）。 | 放轻脚步，或向远处投掷诱饵声响将其引开。 |
| **追光鬼** (`Light Beast`) | 光线 | 移速极快，死咬手电光束与荧光棒光源（带专属笑声）。 | 立刻关灯或躲入藏身点；远抛荧光棒转移仇恨。 |
| **缚丝蛛** (`Thread Spider`) | 蛛网 | 抬起前肢后吐出束缚网（无直接伤害）。 | 前摇瞬间绕墙角断视野；扳手击中可驱散 30 秒。 |
| **拾荒者** (Collector) | 金币 | 夺走随身金币。 | 用磁索钩弹分离赃款，记得回收落地袋。 |
| **清道夫** (Scavenger) | 藏痕 | 调查反复藏匿留下的痕迹。 | 交替使用藏点，提前清理旧痕迹。 |
| **守门人** (Warden) | 移动 | 通电后巡查与封锁出口。 | 安静停步，等让路窗口，高档扫描时用墙遮挡。 |
| **宝箱怪** (`Mimic`) | 陷阱 | 伪装成补给箱，**无法被击杀**。 | 回声箭可照出原形，扳手能敲出伪装，躲藏可甩掉追击。 |

## 深度玩法与系统一览

<table>
<tr><td width="28%"><b>七大主题房间与腐朽墙面</b></td><td>对应七种独特墙面立体材质与中理智（30%–79%）环境音：<strong>共鸣井</strong>（漏管锅炉）、<strong>债务密库</strong>（翘起钢板）、<strong>过载信标</strong>（裂冰冰窖）、<strong>生命交易</strong>（脱落搪瓷病房）、<strong>置换之门</strong>（破砖石窟）、<strong>疯狂契约</strong>（残画木廊）、<strong>借来之心</strong>（动态血肉）。</td></tr>
<tr><td><b>4 名可玩角色档案</b></td><td>可在 <strong>00 无名幸存者</strong>、<strong>01 维修员 程默</strong>、<strong>02 档案员 林岑</strong>、<strong>03 隔离警卫 沈砚</strong> 之间切换，体验不同属性与专属求生主动技能。</td></tr>
<tr><td><b>50 节点三途局外技能网</b></td><td><strong>幽灵</strong>（潜行）、<strong>掠夺者</strong>（高风险收益）、<strong>反击者</strong>（遭遇反制）三条永久成长分支，消耗银行金币解锁并跨局保留。</td></tr>
<tr><td><b>14 种投掷图标与 6 类重做锁具</b></td><td>鼠标滚轮快速切换右下角有库存的投掷物并立即生效；6 种锁具面板与节奏校准界面全面重做，既可手解也可蓄力重投强破。</td></tr>
<tr><td><b>行动风险中枢与节奏校准</b></td><td>出征前自主调节携带金币与风险契约以平衡威胁档位、倍率与阵亡返还比例；藏身点按 <code>空格</code> 进入 <code>Q/W/E/R</code> 节奏校准恢复理智电量（每层上限 90 金币）。</td></tr>
<tr><td><b>6 大模式与解耦音频引擎</b></td><td><strong>剧情序章</strong>（三章）、<strong>经典探索</strong>、<strong>无尽</strong>、<strong>战役</strong>、<strong>每日挑战</strong>、<strong>训练营</strong>；音效、背景音乐与输出设备独立管理，Windows 支持设备异常自动恢复（支持 <code>CANITY_MUSIC=files|builtin</code>）。</td></tr>
</table>

---

## License / 许可证

Released under the **[MIT + NO CLAUDE License (MITNC-1.0)](LICENSE)**. Please read [LICENSE](LICENSE) in full before redistributing or deriving from this work.

<div align="center">

<br/>

**If a zero-engine 3D horror roguelike written in pure C99 sparks joy, consider giving CANITY a ⭐ Star!**  
**如果这款纯 C99 零引擎打造的 3D 恐怖肉鸽让你眼前一亮，欢迎点一颗 ⭐ Star 支持！**

<p>
  <a href="https://github.com/sakurapipi/CANITY/stargazers"><img src="https://img.shields.io/github/stars/sakurapipi/CANITY?style=social" alt="Star CANITY on GitHub"></a>
</p>

<sub><a href="#readme-top">↑ Back to top / 回到顶部</a></sub>

</div>

</details>
