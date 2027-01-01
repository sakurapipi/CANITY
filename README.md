<div align="center">

<a id="readme-top"></a>

<a href="https://github.com/sakurapipi/CANITY/releases/tag/v2.6.0">
  <img src="docs/assets/hero-connection-banner.jpg" alt="CANITY 2.6.0 Connection — Pure C99 First-Person 3D Horror Roguelike Key Art" width="100%" />
</a>

<br/><br/>

<p>
  <a href="https://github.com/sakurapipi/CANITY/releases/tag/v2.6.0"><img src="https://img.shields.io/badge/Release-v2.6.0%20Connection-38bdf8?style=flat-square&logo=github&labelColor=0b111b" alt="Release v2.6.0 Connection" /></a>
  <a href="https://github.com/sakurapipi/CANITY/actions/workflows/ci.yml"><img src="https://img.shields.io/github/actions/workflow/status/sakurapipi/CANITY/ci.yml?branch=main&style=flat-square&logo=githubactions&logoColor=white&label=CI&labelColor=0b111b" alt="CI Status" /></a>
  <img src="https://img.shields.io/badge/Engine-Pure%20C99%20(186%20files)-f59e0b?style=flat-square&logo=c&logoColor=white&labelColor=0b111b" alt="Pure C99 Engine" />
  <img src="https://img.shields.io/badge/Platform-Win64%20%2B%20WebAssembly-818cf8?style=flat-square&labelColor=0b111b" alt="Win64 and WebAssembly" />
  <a href="LICENSE"><img src="https://img.shields.io/badge/License-MITNC--1.0-34d399?style=flat-square&labelColor=0b111b" alt="MITNC-1.0 License" /></a>
</p>

<p>
  <strong>零外部游戏引擎 · 纯 C99 从零手写 · 第一人称 3D 恐怖肉鸽逃生与局域网合作（Beta）</strong><br/>
  <sub>No Unity. No Unreal. No Godot. Handcrafted in pure C99 with CPU-MT &amp; Direct3D 11 Combine 3D rendering, offline single-file WebAssembly, and native Win64 LAN Co-op (Beta).</sub>
</p>

<p>
  <sub>
    <strong>双语主页 / Bilingual</strong> ·
    <a href="README.zh-CN.md">简体中文完整版</a> ·
    <a href="README.en.md">English Documentation</a> ·
    <a href="docs/RELEASE-v2.6.0.md">v2.6.0 发布档案</a> ·
    <a href="https://github.com/sakurapipi/CANITY/releases/tag/v2.6.0">全部下载与校验清单</a>
  </sub>
</p>

<p>
  <a href="https://github.com/sakurapipi/CANITY/releases/download/v2.6.0/CANITY_v2.6.0_win64.zip"><img src="https://img.shields.io/badge/Download%20Windows%20x64%20(14.5%20MB)-0284c7?style=for-the-badge&logo=windows11&logoColor=white" height="36" alt="Download Windows x64" /></a>&nbsp;
  <a href="https://github.com/sakurapipi/CANITY/releases/download/v2.6.0/CANITY_v2.6.0_web_single.html"><img src="https://img.shields.io/badge/Offline%20Single--File%20HTML%20(18.0%20MB)-4f46e5?style=for-the-badge&logo=webassembly&logoColor=white" height="36" alt="Offline Single-File HTML" /></a>&nbsp;
  <a href="https://github.com/sakurapipi/CANITY/releases/tag/v2.6.0"><img src="https://img.shields.io/badge/Release%20Notes%20%26%20SHA--256-0f172a?style=for-the-badge&logo=github&logoColor=white" height="36" alt="Release Notes and SHA-256" /></a>
</p>

</div>

---

## 30 秒极速开局 · Quick Play (`v2.6.0 Connection`)

<table>
  <tr>
    <td width="33.3%" align="center" valign="top">
      <h4>Windows x64 正式版</h4>
      <code>CPU Only · Direct3D 11 Combine</code>
      <p><sub>完整解压后运行 <b>CANITY.exe</b>（游戏内显示 <code>2.6.0 Connection</code>），无需安装 Go 或额外服务端。含单人正式探索与局域网合作（Beta）。</sub></p>
      <a href="https://github.com/sakurapipi/CANITY/releases/download/v2.6.0/CANITY_v2.6.0_win64.zip"><strong>下载 win64.zip (14.5 MB) →</strong></a>
    </td>
    <td width="33.3%" align="center" valign="top">
      <h4>浏览器单文件离线版</h4>
      <code>Emscripten WebAssembly · 零安装</code>
      <p><sub>单个自包含 HTML 文件，双击用桌面浏览器打开即可纯离线单人畅玩，支持本地存档导入导出（点击画面启用音效）。</sub></p>
      <a href="https://github.com/sakurapipi/CANITY/releases/download/v2.6.0/CANITY_v2.6.0_web_single.html"><strong>下载 web_single.html (18.0 MB) →</strong></a>
    </td>
    <td width="33.3%" align="center" valign="top">
      <h4>静态网页部署包 &amp; 校验</h4>
      <code>web.zip · build-manifest.json</code>
      <p><sub>解压后打开 <code>index.html</code> 或部署至任意静态站。完整二进制与网页包的 SHA-256 哈希均记录在官方校验清单。</sub></p>
      <a href="https://github.com/sakurapipi/CANITY/releases/tag/v2.6.0"><strong>查看全部产物与校验 →</strong></a>
    </td>
  </tr>
</table>

> [!IMPORTANT]
> **版本范围与存档须知 · Scope & Save Isolation**
> - **单人正式发布 · 原生联机 Beta**：Windows 版已支持同版本在局域网大厅创建/加入普通与无尽合作房间。本版**不附带**官方托管的公网匹配服务，暂不启用 Steam 邀请；跨路由器好友房需运营方另行部署 HTTPS 信令目录及 STUN/TURN。网页离线包仅提供单人模式。
> - **独立存档保护**：升级前请备份旧档。本版沿用经过验证的独立存档目录 `%LOCALAPPDATA%\CANITY-2.60-Final5`，请勿拿新版存档覆盖旧版文件。

---

## 2.6.0 Connection 实机画面 · Real Engine Captures

<div align="center">
  <img src="docs/assets/connection-260-gallery.jpg" alt="CANITY 2.6.0 Connection real Direct3D 11 Combine engine screenshots" width="100%" />
  <br/>
  <sub>实机画面直出（无引擎滤镜修饰）：锈厂动态积水走廊 · 序章 B-17 立体机械拉杆 · 2.6.0 嵌墙金属设施与腕表探测仪 · 50 节点三途技能网络。</sub><br/>
  <sub>Authentic Windows x64 Direct3D 11 Combine captures — Rust Plant wet corridor, Sector B-17 3D levers, 2.6.0 wall-recessed fixtures &amp; wrist meter, and the 50-node Three-Path Skill Web.</sub>
</div>

<br/>

<table>
  <tr>
    <td width="50%" valign="top">
      <h4>🧱 分层空间 · 嵌墙设施 · 气闸中转站</h4>
      <p>将多层探索路线、嵌墙实体设施（补给柜、机械面板、藏身点）与透明气闸中转站贯通为完整闭环，气闸均压窗口提供紧张的追猎脱身博弈。</p>
      <sub>Layered vertical routes, wall-recessed fixtures, and transparent airlock stations unified into one cohesive survival loop.</sub>
    </td>
    <td width="50%" valign="top">
      <h4>🤝 Windows 原生局域网合作（Beta）</h4>
      <p>支持 2–4 人同版本从局域网大厅创建或加入普通/无尽房间，自由切换 4 名新建模特工角色与各自独立装备，协同探索、救援与高风险撤离。</p>
      <sub>Host or join 2–4 player Normal &amp; Endless rooms over LAN with 4 redesigned operator models and distinct tactical abilities.</sub>
    </td>
  </tr>
  <tr>
    <td width="50%" valign="top">
      <h4>⚡ 纯 CPU 与 Direct3D 11 双 3D 渲染</h4>
      <p>一套引擎原生双通道：多线程纯 C99 软光栅（1280×720 迷宫 <code>4.0 ms</code>，无独显可玩）与 Direct3D 11 GPU Combine 混合加速随时切换，异常时自动回退。</p>
      <sub>Switch seamlessly between multithreaded C99 software 3D (zero GPU needed) and Direct3D 11 GPU Combine hardware acceleration.</sub>
    </td>
    <td width="50%" valign="top">
      <h4>🎧 三段理智动态声景 &amp; 零引擎美学</h4>
      <p>音效、配乐与输出设备解耦，按理智值（≥80% / 30–79% / &lt;30%）在探索主旋律、七大腐朽房间环境音与危急耳鸣追猎层之间无缝过渡。</p>
      <sub>Three-band sanity audio across 7 decaying room architectures, custom embedded CJK bitmap typography, and zero telemetry.</sub>
    </td>
  </tr>
</table>

---

## 引擎架构与双渲染基准 · Architecture & Dual Rendering

<div align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="docs/assets/engine-dark.svg" />
    <source media="(prefers-color-scheme: light)" srcset="docs/assets/engine-light.svg" />
    <img src="docs/assets/engine-dark.svg" alt="CANITY 2.6.0 Pure C99 Architecture, Dual Rendering and CPU-MT Benchmark" width="100%" />
  </picture>
</div>

<br/>

| 渲染通道 / Backend | 技术分工 / Architecture | 切换方式与适用场景 / Usage |
| :--- | :--- | :--- |
| **Direct3D 11 · GPU Combine** | GPU 绘制 3D 网格、腐朽墙面材质、深度遮挡与动态手电阴影；CPU 负责游戏逻辑、后期效果与界面合成；不支持时自动回退。 | 游戏内 **`设置 → 显示 → 画面输出`** 切换，或设环境变量 `CANITY_DEPTH_MODE=combine`。适合现代 Windows 独显/核显主机。 |
| **CPU Only · 多线程软光栅** | 纯 C99 多线程软件 3D 光栅器，并行三角面渲染与 384×384 深度阴影图（相对单线程加速 `4.35×–4.71×`，逐像素哈希一致）。 | 游戏内随时切换或设 `CANITY_DEPTH_MODE=cpu`。适合老旧设备、虚拟机或体验零 GPU 软渲染。 |
| **WebAssembly · 离线单文件** | Emscripten 编译单文件离线 HTML（`18.0 MB`），内置经典渲染、音频与独立浏览器存档导入导出。 | 双击 `CANITY_v2.6.0_web_single.html` 即开即玩，无需安装与服务器（仅单人模式）。 |

---

## 异常猎手生态与反制法则 · The Hunters & Counterplay

游戏内置 **7 类异常实体** × **4 档威胁行为演进**（高档位会记忆、调查、封锁与拦截），配合 **4 名可玩特工**（`00 无名幸存者` · `01 维修员 程默` · `02 档案员 林岑` · `03 隔离警卫 沈砚`）与 **50 节点三途局外技能网**（幽灵 / 掠夺者 / 反击者）：

| 异常实体 / Entity | 感知维度 | 行动规律 / Behavior | 核心求生反制 / Counterplay |
| :--- | :---: | :--- | :--- |
| **听声鬼** · `Sound Hunter` | 声音 | 双目失明，死追最后听到的声响来源。 | 放轻脚步潜行，或向远处投掷声诱器将其引开。 |
| **追光鬼** · `Light Beast` | 光线 | 移速极快，锁定手电光束与燃烧荧光棒。 | 立刻关灯隐蔽，或远抛荧光棒转移其仇恨。 |
| **缚丝蛛** · `Thread Spider` | 蛛网 | 抬起前肢蓄力后射出束缚网（非直接致死）。 | 趁前摇绕墙角断视野；扳手挥击可将其驱散 30 秒。 |
| **拾荒者** · `The Collector` | 金币 | 盯上玩家随身携带的金币并伺机掠夺。 | 用磁索钩弹打落赃款，及时回收地面掉落钱袋。 |
| **清道夫** · `The Scavenger` | 藏痕 | 追踪并调查玩家反复藏匿留下的残留痕迹。 | 交替更换藏身点，提前清理旧痕避免暴露。 |
| **守门人** · `The Warden` | 移动 | 供电恢复后巡查并封锁撤离通道。 | 静止停步保持安静，高档扫描时利用墙体遮挡。 |
| **宝箱怪** · `Mimic` | 陷阱 | 伪装为补给箱突袭，**无法被击杀**。 | 用回声箭照出原形或扳手敲击试探，靠躲藏甩脱追击。 |

---

<details>
<summary><strong>⌨️ 核心操作速查 · Controls Reference</strong></summary>

<br/>

| 动作 / Action | 按键 / Key | 动作 / Action | 按键 / Key |
| :--- | :--- | :--- | :--- |
| 移动 / Move | `W` `A` `S` `D` | 视角观察 / Look | `Mouse` / 右摇杆（`Home` 回正） |
| 冲刺 / Sprint | `Shift` | 交互 / Interact | `E` |
| 手电开关 / Flashlight | `F` | 手摇充电 / Recharge | `R` |
| 扳手蓄力反击 / Wrench | `G`（满蓄准星变金） | 投掷物切换 / Throwables | `鼠标滚轮`（14 种图标） |
| 楼层引导 / Floor Guide | 按住 `L` | 藏身点节奏校准 / Calibrate | 柜内按 `Space`（`Q/W/E/R`） |
| 深入下一层 / Descend | `1` / `Space` | 确认撤离 / Extract | `2` |

</details>

<details>
<summary><strong>🏗️ 源码编译、CI 质量门禁与仓库结构 · Build from Source &amp; Architecture</strong></summary>

<br/>

### Windows 本地构建（MinGW-w64 GCC + Python 3.12）

预编译着色器与嵌入式 3D 模型（`res/depth.c3v`）均已随仓维护，常规编译**无需**安装 Blender：

```powershell
# 1. 校验源文件清单与磁盘 100% 一致
python -X utf8 tools/build_sources.py --check

# 2. 全量编译并运行核心单测、运行时与分区检查
python -X utf8 tools/build_validate.py

# 仅编译可执行文件
python -X utf8 tools/build_validate.py --build-only
```

### 可选：重烘 3D 模型与 HLSL 着色器（Blender 4.5）

```powershell
blender -b --factory-startup --python-exit-code 1 --python ArtSource/Depth.py
python tools/build_volume_shader.py
python tools/build_validate.py --build-only
```

### 持续集成（CI）阻塞门禁

- `tools/build_sources.py --check` — 精确源码清单校验（`186` 核心 C99 源文件）
- `tools/build_validate.py` — 编译、核心回归与分区边界检查（支持 D3D11 WARP）
- `tests/plan20_preview_ui.py` — 发布标识、版本契约与中英本地化字模完整性校验
- `tools/content_check.py` &amp; `tools/skill_layout_check.py` — 猎手生态规则与技能树零重叠布局检查
- `tools/coupling_gate.py` &amp; `tools/budget_check.py` — 架构解耦红线与提交局部性行数预算门禁

### 仓库结构

```text
src/               186 核心 C99 源文件（D3D11/CPU/Web 渲染、解耦音频、猎手 AI、v50 存档）
include/           公共契约头、UI 语义主题、图鉴与系统接口
ArtSource/         Blender 4.5 自动化建模与材质腐朽管线（40 套模型资产）
music/             自适应配乐与节奏谱面清单
l10n/              中英双语本地化词表与内嵌 CJK 点阵字模管线
web/               Emscripten WebAssembly 外壳与无头浏览器回归套件
tools/             构建校验器、实机画面探针与 CI 质量门禁脚本
docs/              历代发布说明（v2.4–v2.6.0）、环境设计文档与视觉资产
```

</details>

---

## License / 开源协议

本项目基于 **[MIT + NO CLAUDE License (MITNC-1.0)](LICENSE)** 发布。二次分发或衍生前请完整阅读 [LICENSE](LICENSE)。

<div align="center">

<br/>

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/assets/hero-dark.svg" />
  <source media="(prefers-color-scheme: light)" srcset="docs/assets/hero-light.svg" />
  <img src="docs/assets/hero-dark.svg" alt="CANITY 2.6.0 Connection" width="460" />
</picture>

<p>
  <strong>喜欢这款零引擎、纯 C99 手写打造的 3D 恐怖肉鸽？欢迎点亮一颗 ⭐ Star 支持！</strong><br/>
  <sub>If a handcrafted pure-C99 3D horror roguelike sparks your curiosity, consider starring the repository.</sub>
</p>

<p>
  <a href="https://github.com/sakurapipi/CANITY/stargazers"><img src="https://img.shields.io/github/stars/sakurapipi/CANITY?style=social" alt="Star CANITY on GitHub" /></a>
</p>

<sub>
  <a href="#readme-top">↑ 回到顶部 / Back to Top</a> ·
  <a href="README.zh-CN.md">简体中文</a> ·
  <a href="README.en.md">English</a> ·
  <a href="docs/RELEASE-v2.6.0.md">v2.6.0 Release Notes</a>
</sub>

</div>
