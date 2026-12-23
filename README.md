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
    <a href="#简体中文">简体中文</a> ·
    <a href="README.en.md">English Only</a> ·
    <a href="README.zh-CN.md">中文独立页</a> ·
    <a href="docs/RELEASE-v2.5.4.md">v2.5.4 Notes</a> ·
    <a href="docs/DEPTH-2.5.3.md">Depth 3D Guide</a>
  </sub>
</p>

<p>
  <a href="https://github.com/sakurapipi/CANITY/releases/download/v2.5.4/CANITY_v2.5.4_win64.zip"><img src="https://img.shields.io/badge/Download%20Win64%20(v2.5.4)-0ea5e9?style=for-the-badge&logo=windows11&logoColor=white" height="36" alt="Download Windows x64"></a>&nbsp;
  <a href="https://github.com/sakurapipi/CANITY/releases/download/v2.5.4/CANITY_v2.5.4_web_single.html"><img src="https://img.shields.io/badge/Play%20Single--File%20HTML-6366f1?style=for-the-badge" height="36" alt="Download Single-File Web"></a>&nbsp;
  <a href="#build-from-source"><img src="https://img.shields.io/badge/Build%20in%20Pure%20C99-0f172a?style=for-the-badge&logo=c&logoColor=white" height="36" alt="Build from Source"></a>
</p>

</div>

---

<a id="english"></a>

**No Unity. No Unreal. No Godot.** Every corridor wall, dynamic flashlight shadow, procedural floor, sound-driven hunter state machine, embedded CJK bitmap font, and transactional `v47` save is engineered from scratch in C99 (+ HLSL for optional Direct3D 11 acceleration).

**Play anywhere, with no catch.** Extract an 8.8 MB Windows x64 archive with full 3D rendering, or open a self-contained single-file HTML build in your browser — no launcher, no account, no telemetry.

## What changed in 2.54

The title screen plays the exploration minigame theme. At 60% sanity or higher, the recording continues into the facility. Below 60%, listen for the sound of the room you enter. Below 30%, the crisis track and ringing take over.

- Hearing and light hunters keep their distinct laughs at **20% less gain** than the last local build. Footsteps and music keep their own volume settings.
- Scroll the mouse wheel to select a throwable. The lower-right rack shows your selection, count and available neighbours. You can throw as soon as the selection changes.
- On Windows, look for torn portraits, split ice and breathing walls. The 30 higher-tier creature models have clearer silhouettes. Lock panels now have physical dials, faders and gauges.

[Full notes and save compatibility](docs/RELEASE-v2.5.4.md)

## Quick Play

<table dir="ltr">
<tr>
  <td width="33%" align="center" valign="top">
    <strong>Windows x64 (Full 3D)</strong><br/>
    <code>D3D11 Combine + CPU-MT</code>
    <p>40 embedded 3D hunter models, dynamic flashlight shadows, ±80° vertical look (<code>Home</code> to recenter).</p>
    <a href="https://github.com/sakurapipi/CANITY/releases/download/v2.5.4/CANITY_v2.5.4_win64.zip"><strong>Download win64.zip →</strong></a>
  </td>
  <td width="33%" align="center" valign="top">
    <strong>Single-File Web (Offline)</strong><br/>
    <code>Emscripten WebAssembly</code>
    <p>One standalone HTML file with classic renderer, audio, and save import/export. Just double-click.</p>
    <a href="https://github.com/sakurapipi/CANITY/releases/download/v2.5.4/CANITY_v2.5.4_web_single.html"><strong>Download single.html →</strong></a>
  </td>
  <td width="33%" align="center" valign="top">
    <strong>Static Web Host</strong><br/>
    <code>CANITY_v2.5.4_web.zip</code>
    <p>Deploy on any static server or preview locally via <code>python -m http.server 8080</code>.</p>
    <a href="https://github.com/sakurapipi/CANITY/releases/latest"><strong>All v2.5.4 Assets →</strong></a>
  </td>
</tr>
</table>

> [!TIP]
> **Windows Launchers:** Keep the `music/` folder next to `canity.exe`. Launch `canity.exe` directly to keep existing `v47` saves, or use `GPU Combine 启动.cmd` / `纯CPU启动.cmd` for an isolated `%LOCALAPPDATA%\CANITY-2.53-Local` profile. If D3D11 is unavailable, CANITY falls back to multithreaded CPU 3D automatically.

**Controls at a glance:** `WASD` Move · `Mouse / Right Stick` Look (±80° vertical, `Home` recenter) · `F` Flashlight · `R` Recharge · `Shift` Sprint · `E` Interact · `G` Wrench · `1 / Space` Descend · `2` Extract · `Space` (in hideout) Rhythm Calibration (`Q/W/E/R`)

<p>
  <em>Love handcrafted C99 game engines? Join our stargazers:</em>&nbsp;
  <a href="https://github.com/sakurapipi/CANITY/stargazers"><img src="https://img.shields.io/github/stars/sakurapipi/CANITY?style=social" alt="Star CANITY on GitHub"></a>
</p>

---

## Dual Rendering Modes (Windows x64)

CANITY v2.5.4 ships with **two selectable 3D rendering paths** sharing the exact same 40 hunter models, 3D corridors, dynamic flashlight shadows, and ±80° vertical camera:

| Mode | How It Works | Best For |
|---|---|---|
| **CPU Only** (`纯 CPU 模式`) | Pure C99 multithreaded software 3D rasterizer — parallel triangle drawing, 384×384 flashlight shadow map, and scaling (v2.5.3 baseline `4.0 ms` maze @ 1280×720). | Integrated graphics, older laptops, VMs, or testing zero-GPU software 3D. |
| **CPU + GPU Combine** (`GPU Combine`) | **Direct3D 11 GPU** renders 3D meshes, textures, depth occlusion, and dynamic shadows; **CPU** runs game logic, post-FX, and HUD compositing. Auto-falls back to `CPU Only` if D3D11 is unavailable. | Dedicated GPUs / modern Windows PCs for highest visual clarity & headroom. |

**Three ways to switch:**
1. **In-game menu:** `Settings → Display → Presentation Mode` → choose **`CPU Only`** or **`GPU Combine`** (displays live active route status).
2. **Bundled launchers:** Double-click **`纯CPU启动.cmd`** or **`GPU Combine 启动.cmd`** (uses isolated `%LOCALAPPDATA%\CANITY-2.53-Local` saves).
3. **Environment variable:** Set `CANITY_DEPTH_MODE=cpu` or `CANITY_DEPTH_MODE=combine` before launching `canity.exe`.

---

## Inside the Facility

<div align="center">
  <img src="docs/assets/gameplay-preview.png" alt="CANITY in-game first-person screenshot inside sector B-17 holding the industrial wrench with flashlight, sanity, threat tier, and objective HUD" width="96%">
  <br/>
  <sub>Real gameplay capture from CANITY v2.5.3 (Prologue Sector B-17): procedural corridor, industrial wrench, flashlight &amp; sprint telemetry, sanity meter, and live threat tier HUD — rendered straight from C99.</sub>
</div>

---

## The Hunters & Counterplay

Every creature in CANITY operates on a distinct sensory rule — **pure stats never save you; learning each counter does.** Across **10 hunter archetypes × 4 threat tiers** (**I Cold Blue → II Blue Violet → III Amber → IV Blood Red**), models physically mutate from intact rigs into exposed cages and torn plating (**40 embedded 3D Blender variants**, animated in C99 at runtime).

| Entity | Sense | Behavior | Survival Counter |
|---|:---:|---|---|
| **Sound Hunter** (`听声鬼`) | Sound | Blind — stalks straight toward the last noise it heard. | Walk quietly, or throw a decoy far away to misdirect it. |
| **Light Beast** (`追光鬼`) | Light | Fast — locks onto flashlight beams and active flares. | Cut your flashlight, duck into cover, or toss a flare away. |
| **Thread Spider** (`缚丝蛛`) | Web | Raises forelegs before firing a non-lethal restraining web. | Break line of sight during wind-up; a wrench hit banishes it for 30s. |
| **The Collector** (`拾荒者`) | Gold | Drawn to deeper floors (up to 3 encounters per run). | Steals 20% / 30% / 40% of carried gold on touch; strike to reclaim. |
| **The Scavenger** (`清道夫`) | Time | Summoned by 3 consecutive locker entries or 180s of passivity. | Don't camp hideouts; push forward during its 35s cooldown. |
| **The Warden** (`守门人`) | Motion | Patrols the extraction route once the exit breaker is powered. | **It only sees movement.** Freeze completely and it walks right past. |
| **Mimic** (`宝箱怪`) | Trap | Disguised as a supply crate. **Cannot be killed.** | Reveal with Echo, flush with a wrench, break chase by hiding. |

---

## Deep Roguelike Systems

<table>
<tr><td width="28%"><b>Risk-Reward Extraction</b></td><td>Scavenge procedural floors for coins, supplies, and fuses to power the exit — then gamble on pushing deeper for higher multipliers or banking your haul safely.</td></tr>
<tr><td><b>51-Node Meta Skill Tree</b></td><td>Three permanent branches — <strong>Ghost</strong> (stealth), <strong>Predator</strong> (risk/reward), and <strong>Counter-strike</strong> (encounter reversal) — funded by banked gold across runs.</td></tr>
<tr><td><b>Bank, Threat &amp; Debt Vault</b></td><td>Choose how much gold to carry into each run. Carried wealth raises starting threat tiers and loot potential; hidden debt vaults carry independent jackpots.</td></tr>
<tr><td><b>Hideout Rhythm Minigame</b></td><td>Press <code>Space</code> inside a hideout to pause passive sanity &amp; battery drain. Hit <code>Q/W/E/R</code> combos to recover vitals and earn up to 90 bonus coins per floor (5 misses ends calibration safely).</td></tr>
<tr><td><b>6 Distinct Game Modes</b></td><td><strong>Story Prologue</strong> (3 narrative chapters), <strong>Classic</strong>, <strong>Endless</strong>, <strong>Campaign</strong>, <strong>Daily Challenge</strong>, and <strong>Training</strong>.</td></tr>
<tr><td><b>Adaptive Horror Audio</b></td><td>6 dynamic music states (<code>menu</code>, <code>explore</code>, <code>safe</code>, <code>chase</code>, <code>victory</code>, <code>defeat</code>) reacting to sanity and pursuit; toggle <code>CANITY_MUSIC=files</code> or <code>builtin</code>.</td></tr>
</table>

---

## Pure C99 Engine Architecture &amp; Benchmark

<div align="center">
<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/assets/engine-dark.svg">
  <source media="(prefers-color-scheme: light)" srcset="docs/assets/engine-light.svg">
  <img alt="CANITY Zero-Engine Pure C99 Architecture and Multithreaded CPU Render3D Benchmark" src="docs/assets/engine-dark.svg" width="100%">
</picture>
<br/>
<sub>v2.5.3 baseline measured on Windows (Intel Core i7-13620H, 1280×720 output, 960×540 scene, 384×384 shadow map, 60 frames/scene, Render3D only). Identical pixel sample hashes confirm bit-exact visual parity with 4.35×–4.71× faster software rendering.</sub>
</div>

---

<a id="build-from-source"></a>

<details>
<summary><strong>Build from Source, Art Pipeline, CI Gates &amp; Repository Layout</strong></summary>

### Build on Windows (MinGW-w64 GCC + Python 3.12)

Precompiled shader bytecode arrays and exported 3D meshes (`res/depth.c3v`) are checked into the repository — Blender is **not** required for an ordinary build:

```powershell
# Verify source manifest + build & run the validation suite
python -X utf8 tools/build_sources.py --check
python -X utf8 tools/build_validate.py

# Or build executable only
python -X utf8 tools/build_validate.py --build-only
```

### Regenerate 3D Art &amp; HLSL Shaders (Optional, requires Blender 4.5)

```powershell
blender -b --factory-startup --python-exit-code 1 --python ArtSource/Depth.py
python tools/build_volume_shader.py
python tools/build_validate.py --build-only
```

### Continuous Quality Gates

- `tools/build_sources.py --check` — exact source manifest verification (`165` C99 files).
- `tools/content_check.py` — verifies bestiary entries, counterplay redlines, and all `51` skill tree tables.
- `tools/skill_layout_check.py` — asserts zero off-screen or overlapping skill nodes.
- `tools/coupling_gate.py` &amp; `tools/budget_check.py` — architectural coupling and commit-locality enforcement.

### Repository Layout

```text
src/               165 C99 files (renderer, D3D11/CPU/Web platforms, AI, audio, v47 saves)
include/           Headers, UI semantic theme, bestiary & monster evolution contracts
ArtSource/         Procedural Blender 4.5 generator (Depth.py) & 40 monster variant scenes
music/             Adaptive MP3/WAV soundtrack & rhythm chart manifests
l10n/              EN / ZH-CN localization tables & embedded CJK bitmap font pipeline
web/               Emscripten WebAssembly shell & browser regression tests
tools/             Build validators, content/layout/coupling/budget checkers & probes
docs/              Release notes (v2.4–v2.5.4), Depth 3D guide & visual assets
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
    <a href="https://github.com/sakurapipi/CANITY/releases/latest">下载 v2.5.4 正式版</a> ·
    <a href="docs/RELEASE-v2.5.4.md">v2.5.4 发布说明</a> ·
    <a href="docs/DEPTH-2.5.3.md">3D 渲染与启动指南</a>
  </sub>
</p>

> **零外部游戏引擎 · 纯 C99 从零打造 · 第一人称 3D 恐怖肉鸽逃生。**  
> CANITY（《失序协议》）由 **165 个纯 C99 源文件**构建，以**探索、声音、光线、理智与高风险撤离**为核心，在 Windows 上同时提供 **Direct3D 11 混合渲染** 与 **多线程纯 CPU 软件 3D 光栅化**，内置 **40 个四档进化 3D 猎手模型**，并附带浏览器单文件 WebAssembly 版本即开即玩。

**纯本地、零门槛、零套路。** 无 Unity/Unreal/Godot 依赖，无启动器、无账号、无遥测。解压 8.8 MB Windows 压缩包即可畅玩完整 3D 版，或双击单文件 HTML 在浏览器随时开局。

## 2.54 正式版更新

主菜单改用探索小游戏原曲。理智值达到 60% 时，进入设施后原曲继续播放。理智降至 30% 至不足 60% 时，七种房间各有环境声。低于 30% 时，危机曲和耳鸣接管，新增三组错拍惊吓。

- 听声鬼和追光怪的笑声比上一轮本地试玩版降低 **20% 音量增益**。音色、距离、节奏保持原样，脚步声与音乐不受影响。
- 滚轮切换投掷物，右下角显示当前物品、数量和相邻选项。切换立即生效，无需等动画结束。
- Windows 版新增残画、裂冰和会呼吸的血肉墙，调整 30 套高阶怪物模型的姿态。解谜面板增加旋钮、推杆和仪表刻度。

[完整更新与存档说明](docs/RELEASE-v2.5.4.md)

## 30 秒极速开玩

<table dir="ltr">
<tr>
  <td width="33%" align="center" valign="top">
    <strong>Windows x64 完整 3D 版</strong><br/>
    <code>D3D11 混合 + 多线程 CPU</code>
    <p>40 个内嵌 3D 猎手模型、动态手电阴影、±80° 上下观察（<code>Home</code> 回正）。</p>
    <a href="https://github.com/sakurapipi/CANITY/releases/download/v2.5.4/CANITY_v2.5.4_win64.zip"><strong>下载 win64.zip →</strong></a>
  </td>
  <td width="33%" align="center" valign="top">
    <strong>浏览器单文件 HTML（离线即玩）</strong><br/>
    <code>Emscripten WebAssembly</code>
    <p>单个 HTML 文件内置经典渲染、完整音效与存档导入导出，双击即可开玩。</p>
    <a href="https://github.com/sakurapipi/CANITY/releases/download/v2.5.4/CANITY_v2.5.4_web_single.html"><strong>下载 single.html →</strong></a>
  </td>
  <td width="33%" align="center" valign="top">
    <strong>静态网页部署包</strong><br/>
    <code>CANITY_v2.5.4_web.zip</code>
    <p>解压后运行 <code>python -m http.server 8080</code>，打开 <code>http://127.0.0.1:8080/</code>。</p>
    <a href="https://github.com/sakurapipi/CANITY/releases/latest"><strong>查看全部 v2.5.4 产物 →</strong></a>
  </td>
</tr>
</table>

> [!NOTE]
> **Windows 启动说明：** 完整解压并保留同目录的 `music/` 文件夹。直接双击 `canity.exe` 沿用原有 `v47` 存档；如需隔离试玩进度，可使用 `GPU Combine 启动.cmd` 或 `纯CPU启动.cmd`（共用独立目录 `%LOCALAPPDATA%\CANITY-2.53-Local`）。部分机型若不支持 D3D11，将自动无缝回退纯 CPU 3D 渲染。

**核心键位：** `WASD` 移动 · `鼠标 / 右摇杆` 观察（上下 ±80°，`Home` 回正）· `F` 手电筒 · `R` 充电 · `Shift` 冲刺 · `E` 交互 · `G` 扳手反击 · `1 / 空格` 深入下一层 · `2` 确认撤离 · 藏身点内 `空格` 开启校准小游戏（`Q/W/E/R`）

## 双渲染模式：纯 CPU 与 CPU + GPU Combine（Windows x64）

CANITY v2.5.4 原生内置**两套可自由切换的 3D 渲染模式**，共享同一套 40 个猎手 3D 模型、立体走廊、动态手电阴影与 ±80° 上下视角：

| 渲染模式 | 架构分工 | 适用场景 |
|---|---|---|
| **纯 CPU 模式** (`CPU Only`) | 纯 C99 多线程软件 3D 光栅化，并行绘制三角面、384×384 手电深度阴影与画面缩放（v2.5.3 基准，1280×720 迷宫平均 `4.0 ms`）。 | 核显、老电脑、虚拟机，或体验无显卡纯 CPU 3D 渲染。 |
| **CPU + GPU 混合模式** (`GPU Combine`) | **Direct3D 11 GPU** 负责立体网格、材质、深度遮挡与动态阴影；**CPU** 负责游戏逻辑、后期效果与界面合成；设备不支持时自动无缝回退至纯 CPU。 | 现代 Windows 电脑与独立显卡，画质与性能余量最佳。 |

**三种切换方式：**
1. **游戏内直接切换**：进入 **「设置 → 显示 → 画面输出」**，在 **`CPU Only`（仅用 CPU）** 与 **`GPU Combine`（GPU 画面合成）** 之间切换，面板会实时显示当前生效通道。
2. **双击附带启动脚本**：解压后直接运行 **`纯CPU启动.cmd`** 或 **`GPU Combine 启动.cmd`**（共用独立目录 `%LOCALAPPDATA%\CANITY-2.53-Local`）。
3. **环境变量控制**：启动 `canity.exe` 前设置 `CANITY_DEPTH_MODE=cpu` 或 `CANITY_DEPTH_MODE=combine`。

## 猎手生态与求生反制

CANITY 的每一种异常体都遵循独立感知逻辑——**堆数值救不了你，看懂反制规则才能活着走出设施。** **10 组猎手原型 × 4 档威胁色阶**（**I 冷蓝 → II 蓝紫 → III 琥珀 → IV 血红**），共 **40 个内置 3D 变形模型**随威胁升级逐步破甲畸变，由 C99 引擎实时驱动关节动画。

| 异常实体 | 感知维度 | 行动规律 | 求生反制 |
|---|:---:|---|---|
| **听声鬼** (`Sound Hunter`) | 声音 | 双目失明，循着最后听到的声响逼近。 | 放轻脚步，或向远处投掷诱饵声响将其引开。 |
| **追光鬼** (`Light Beast`) | 光线 | 移速极快，死咬手电光束与荧光棒光源。 | 立刻关灯或躲入藏身点；远抛荧光棒转移仇恨。 |
| **缚丝蛛** (`Thread Spider`) | 蛛网 | 抬起前肢后吐出束缚网（无直接伤害）。 | 前摇瞬间绕墙角断视野；扳手击中可驱散 30 秒。 |
| **拾荒者** (`The Collector`) | 金币 | 越深层越易现身，每局最多出现 3 次。 | 接触依次偷走当前金币 20% / 30% / 40%；扳手击中可夺回赃款。 |
| **清道夫** (`The Scavenger`) | 时间 | 连续进出藏身点 3 次，或 180 秒无遭遇触发。 | 别反复躲藏苟活；抓住其离去后的 35 秒冷却突进。 |
| **守门人** (`The Warden`) | 移动 | 配电箱通电后开始在出口撤离路上巡逻。 | **只对移动产生反应。** 彻底站立不动，它会从你面前走过。 |
| **宝箱怪** (`Mimic`) | 陷阱 | 伪装成补给箱，**无法被击杀**。 | 回声箭可照出原形，扳手能敲出伪装，躲藏可甩掉追击。 |

## 核心系统一览

<table>
<tr><td width="28%"><b>探索、通电与撤离博弈</b></td><td>深入程序生成的设施楼层，搜刮金币、补给与保险丝为出口通电，随后抉择继续下潜搏取更高倍率，还是见好就收安全撤离。</td></tr>
<tr><td><b>51 节点三系局外技能树</b></td><td><strong>幽灵</strong>（潜行）、<strong>掠夺者</strong>（高风险收益）、<strong>反击者</strong>（遭遇反制）三条成长线，消耗银行存款解锁并跨局永久保留。</td></tr>
<tr><td><b>银行、威胁档位与债务密库</b></td><td>出发前自主决定携带多少金币入场，平衡本局风险与撤离收益；局内商店仅限藏身点开启，修整服务不限次数但每次价格翻倍；隐藏点与债务密库拥有独立奖池。</td></tr>
<tr><td><b>藏身点节奏校准小游戏</b></td><td>藏身状态下按 <code>空格</code> 进入，暂停被动理智与电量消耗；按 <code>Q/W/E/R</code> 连击恢复状态并赚取每层最高 90 金币（累计超过 5 次失误自动退出并保留藏身状态）。</td></tr>
<tr><td><b>6 大可玩模式</b></td><td><strong>剧情序章</strong>（三章完整叙事）、<strong>经典模式</strong>、<strong>无尽模式</strong>、<strong>主题战役</strong>、<strong>每日挑战</strong> 与 <strong>训练营</strong>。</td></tr>
<tr><td><b>动态氛围音乐协议</b></td><td>配乐随场景与理智状态实时调度（探索/安全/追逐/胜负），桌面端支持 <code>CANITY_MUSIC=files</code> 或 <code>builtin</code> 切换。</td></tr>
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
