# CANITY 2.6 · Connection

[简体中文](README.zh-CN.md) · [English](README.en.md) · [双语 / Bilingual](README.md)

## 下载与开局

- [Windows x64 正式包](https://github.com/sakurapipi/CANITY/releases/download/v2.6.0/CANITY_v2.6.0_win64.zip)：完整解压，运行 **CANITY.exe**。正式版的游戏内名称是 **2.6.0 Connection**。
- [离线网页版（单文件）](https://github.com/sakurapipi/CANITY/releases/download/v2.6.0/CANITY_v2.6.0_web_single.html)：用桌面浏览器打开即可单人游玩，无需安装。[网页 ZIP](https://github.com/sakurapipi/CANITY/releases/download/v2.6.0/CANITY_v2.6.0_web.zip) 包含相同的 HTML 和许可证。
- [发布说明、全部下载与 SHA-256 校验清单](https://github.com/sakurapipi/CANITY/releases/tag/v2.6.0) · [本版源码](https://github.com/sakurapipi/CANITY/tree/v2.6.0)

这一版把分层探索、嵌墙设施与气闸中转站连成完整路线，并在 Windows 增加合作房间。**单人正式发布，原生联机仍属测试功能。** 同版本可从局域网大厅建房、加入；没有默认上线的公网匹配服务器，不支持 Steam 邀请。跨路由器联机需要另行配置 HTTPS 信令目录及 STUN/TURN，尚未完成真实异地双机验收。

升级前备份旧存档。本版沿用独立的 `%LOCALAPPDATA%\CANITY-2.60-Final5`，不要拿新版存档覆盖旧档。

<details>
<summary>历史画面与玩法手册 / Archived illustrated guide (v2.5.5)</summary>

<div align="center">

<a id="readme-top"></a>

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/assets/hero-dark.svg">
  <source media="(prefers-color-scheme: light)" srcset="docs/assets/hero-light.svg">
  <img alt="CANITY v2.5.5 — 纯 C99 第一人称 3D 恐怖肉鸽引擎" src="docs/assets/hero-dark.svg" width="100%">
</picture>

<br/>

<h1>C A N I T Y · 失序协议</h1>

<p>
  <strong>零外部游戏引擎 · 纯 C99 从零手写 · 第一人称 3D 恐怖肉鸽逃生。</strong><br/>
  基于 <strong>165 个纯 C99 源文件</strong>构建，原生支持 <strong>纯 CPU</strong> 与 <strong>D3D11 GPU Combine</strong> 双 3D 渲染、<strong>40 个进化 3D 猎手（2.55 重制 30 套高阶模型）</strong>、<strong>七类腐朽墙面</strong>、<strong>七房间动态环境音</strong>与浏览器单文件即开即玩。
</p>

<p>
  <a href="https://github.com/sakurapipi/CANITY/releases/tag/v2.5.5"><img src="https://img.shields.io/badge/release-v2.5.5%20%E6%AD%A3%E5%BC%8F%E7%89%88-8dc9ed?style=flat-square&logo=github&labelColor=0f172a" alt="Release v2.5.5"></a>
  <a href="https://github.com/sakurapipi/CANITY/actions"><img src="https://img.shields.io/badge/CI-272%20%E9%A1%B9%E9%97%A8%E7%A6%81%E9%80%9A%E8%BF%87-10b981?style=flat-square&logo=githubactions&logoColor=white" alt="CI 272 Passing"></a>
  <img src="https://img.shields.io/badge/C99-165%20%E6%BA%90%E6%96%87%E4%BB%B6-3b82f6?style=flat-square&logo=c&logoColor=white" alt="Pure C99">
  <img src="https://img.shields.io/badge/%E5%B9%B3%E5%8F%B0-Win64%20%2B%20WebAssembly-6366f1?style=flat-square" alt="Win64 and WebAssembly">
  <a href="LICENSE"><img src="https://img.shields.io/badge/license-MITNC--1.0-334155?style=flat-square" alt="MITNC-1.0"></a>
</p>

<p>
  <sub>
    <a href="README.md">English / 双语主页</a> ·
    <a href="README.en.md">English Only</a> ·
    <strong>简体中文</strong> ·
    <a href="docs/RELEASE-v2.5.5.md">v2.5.5 发布说明</a> ·
    <a href="docs/HORROR3_ENVIRONMENT.md">七大主题房间建筑说明</a>
  </sub>
</p>

<p>
  <a href="https://github.com/sakurapipi/CANITY/releases/download/v2.5.5/CANITY_v2.5.5_win64.zip"><img src="https://img.shields.io/badge/%E4%B8%8B%E8%BD%BD%20Win64%20(v2.5.5)-0ea5e9?style=for-the-badge&logo=windows11&logoColor=white" height="36" alt="下载 Win64 v2.5.5"></a>&nbsp;
  <a href="https://github.com/sakurapipi/CANITY/releases/download/v2.5.5/CANITY_v2.5.5_web_single.html"><img src="https://img.shields.io/badge/%E5%8D%95%E6%96%87%E4%BB%B6%E7%BD%91%E9%A1%B5%E5%8D%B3%E7%8E%A9-6366f1?style=for-the-badge" height="36" alt="单文件 HTML v2.5.5"></a>
</p>

</div>

---

## 30 秒极速开玩（`v2.5.5 正式版`）

- **Windows x64 完整 3D 版**：下载解压 [`CANITY_v2.5.5_win64.zip`](https://github.com/sakurapipi/CANITY/releases/download/v2.5.5/CANITY_v2.5.5_win64.zip)，保留同目录 `music/` 文件夹，双击 `canity.exe` 沿用正式版 `v47` 存档；或运行 `GPU Combine 启动.cmd` / `纯CPU启动.cmd` 独立试玩。
- **浏览器单文件版**：下载 [`CANITY_v2.5.5_web_single.html`](https://github.com/sakurapipi/CANITY/releases/download/v2.5.5/CANITY_v2.5.5_web_single.html) 双击离线开玩（首次点击画面启用音频），或解压 `web.zip` 运行 `python -m http.server 8080`。
- **键位速览**：`WASD` 移动 · `鼠标/右摇杆` 观察（±80°，`Home` 回正）· `鼠标滚轮` 切换有库存投掷物（14 种图标）· `F` 手电筒 · `R` 充电 · `Shift` 冲刺 · `E` 交互 · `G` 扳手 · `1 / 空格` 深入 · `2` 撤离 · 藏身点 `空格` 节奏校准（`Q/W/E/R`）。

## 双渲染模式（Windows x64）

- **纯 CPU 模式（`CPU Only`）**：纯 C99 多线程软件 3D 光栅化，并行绘制三角面、动态手电阴影与画面缩放（1280×720 迷宫平均 `4.0 ms`），无需独立显卡也能运行完整 3D 场景与 40 个猎手模型。
- **CPU + GPU 混合模式（`GPU Combine`）**：Direct3D 11 GPU 绘制 3D 立体场景、腐朽材质、深度遮挡与动态阴影，CPU 处理游戏逻辑、后期效果与界面合成；设备不支持 D3D11 时自动无缝回退至纯 CPU。
- **切换方式**：在游戏内 **「设置 → 显示 → 画面输出」** 选择 `CPU Only` / `GPU Combine`，或双击附带的 **`纯CPU启动.cmd`** / **`GPU Combine 启动.cmd`**，也可通过环境变量 `CANITY_DEPTH_MODE=cpu|combine` 指定。

## 实机 3D 画面与架构基准

<div align="center">
  <img src="docs/assets/gameplay-preview.jpg" alt="CANITY v2.5.4 Windows 原生 D3D11 锈厂走廊实机截图" width="96%">
  <br/>
  <sub>CANITY v2.5.4（Direct3D 11 GPU Combine）实机画面：锈厂立体漏管墙面、悬垂电缆、湿滑积水反光、3D 双手扳手/荧光棒与右下角全新投掷图标栏。</sub>
</div>

<br/>

<div align="center">
  <img src="docs/assets/showcase-gallery.jpg" alt="CANITY v2.5.4 四宫格实机画廊" width="96%">
  <br/>
  <sub>立体石砌廊柱与新版投掷栏 · 序章 B-17 立体机械拉杆 · 51 节点三途技能网 · 行动风险中枢与四档威胁预测。</sub>
</div>

<br/>

<div align="center">
<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/assets/engine-dark.svg">
  <source media="(prefers-color-scheme: light)" srcset="docs/assets/engine-light.svg">
  <img alt="CANITY v2.5.5 纯 C99 架构、三段理智动态声景与多线程 CPU 性能对比" src="docs/assets/engine-dark.svg" width="100%">
</picture>
</div>

## v2.5.5 核心更新

右腕仪表只探测以玩家所在格为中心的 **9×9** 区域，优先指向带锁宝箱。解锁后自动指向下一只，范围内没有目标时收起指针。躲藏成功不再弹字幕，被目击时仍会警告。

另有屏幕自适应、损坏灯具、画面平滑缩放和道具模型升级。[完整更新说明](docs/RELEASE-v2.5.5.md)

## 猎手生态与反制法则

| 异常实体 | 感知维度 | 行动规律 | 求生反制 |
|---|:---:|---|---|
| **听声鬼** | 声音 | 双目失明，循着最后听到的声响逼近。 | 放轻脚步，或向远处投掷声响引开它。 |
| **追光鬼** | 光线 | 移速极快，追逐手电或荧光棒光源。 | 关灯或躲藏，向远处抛荧光棒转移仇恨。 |
| **缚丝蛛** | 蛛网 | 抬起前肢后吐出束缚网（无直接伤害）。 | 前摇时绕墙角断视野；扳手击中驱散 30 秒。 |
| **拾荒者** | 金币 | 深层更易出现，每局最多三次。 | 接触偷走金币 20%/30%/40%；扳手击中可夺回赃款。 |
| **清道夫** | 时间 | 连续躲藏 3 次或 180 秒无遭遇触发。 | 避免反复躲藏，利用其 35 秒冷却空档突进。 |
| **守门人** | 移动 | 配电箱通电后巡逻撤离路线。 | **只对移动有反应**，站立不动它会直接走过。 |
| **宝箱怪** | 陷阱 | 伪装成箱子，**无法击杀**。 | 回声箭照出原形，扳手敲出伪装，躲藏甩掉。 |

## 许可证

采用 **[MIT + NO CLAUDE License (MITNC-1.0)](LICENSE)** 开源协议，详见 [LICENSE](LICENSE)。

<div align="center">

<p>
  <a href="https://github.com/sakurapipi/CANITY/stargazers"><img src="https://img.shields.io/github/stars/sakurapipi/CANITY?style=social" alt="点亮 Star"></a>
</p>

</div>

</details>
