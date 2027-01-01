<div align="center">

<a id="readme-top"></a>

<a href="https://github.com/sakurapipi/CANITY/releases/tag/v2.6.0">
  <img src="docs/assets/hero-connection-banner.jpg" alt="CANITY 2.6.0 Connection — 纯 C99 第一人称 3D 恐怖肉鸽" width="100%" />
</a>

<br/><br/>

<p>
  <a href="https://github.com/sakurapipi/CANITY/releases/tag/v2.6.0"><img src="https://img.shields.io/badge/正式版-v2.6.0%20Connection-38bdf8?style=flat-square&logo=github&labelColor=0b111b" alt="v2.6.0 Connection" /></a>
  <a href="https://github.com/sakurapipi/CANITY/actions/workflows/ci.yml"><img src="https://img.shields.io/github/actions/workflow/status/sakurapipi/CANITY/ci.yml?branch=main&style=flat-square&logo=githubactions&logoColor=white&label=CI&labelColor=0b111b" alt="CI 状态" /></a>
  <img src="https://img.shields.io/badge/引擎-纯%20C99%20(186%20源文件)-f59e0b?style=flat-square&logo=c&logoColor=white&labelColor=0b111b" alt="纯 C99 引擎" />
  <img src="https://img.shields.io/badge/平台-Win64%20%2B%20WebAssembly-818cf8?style=flat-square&labelColor=0b111b" alt="Win64 与 WebAssembly" />
  <a href="LICENSE"><img src="https://img.shields.io/badge/协议-MITNC--1.0-34d399?style=flat-square&labelColor=0b111b" alt="MITNC-1.0" /></a>
</p>

<p>
  <strong>零外部游戏引擎 · 纯 C99 从零手写 · 第一人称 3D 恐怖肉鸽逃生与局域网合作（Beta）</strong><br/>
  <sub>不依赖 Unity / Unreal / Godot。原生提供纯 CPU 多线程软光栅与 Direct3D 11 混合渲染、7 类进化猎手、七大腐朽主题建筑与离线单文件网页即开即玩。</sub>
</p>

<p>
  <sub>
    <a href="README.md">双语主页</a> ·
    <strong>简体中文</strong> ·
    <a href="README.en.md">English</a> ·
    <a href="docs/RELEASE-v2.6.0.md">v2.6.0 发布说明</a> ·
    <a href="docs/HORROR3_ENVIRONMENT.md">七大主题房间设计</a>
  </sub>
</p>

<p>
  <a href="https://github.com/sakurapipi/CANITY/releases/download/v2.6.0/CANITY_v2.6.0_win64.zip"><img src="https://img.shields.io/badge/下载%20Windows%20x64%20(14.5%20MB)-0284c7?style=for-the-badge&logo=windows11&logoColor=white" height="36" alt="下载 Windows x64" /></a>&nbsp;
  <a href="https://github.com/sakurapipi/CANITY/releases/download/v2.6.0/CANITY_v2.6.0_web_single.html"><img src="https://img.shields.io/badge/下载单文件离线网页版%20(18.0%20MB)-4f46e5?style=for-the-badge&logo=webassembly&logoColor=white" height="36" alt="下载单文件离线网页版" /></a>&nbsp;
  <a href="https://github.com/sakurapipi/CANITY/releases/tag/v2.6.0"><img src="https://img.shields.io/badge/查看发布页与%20SHA--256-0f172a?style=for-the-badge&logo=github&logoColor=white" height="36" alt="查看发布页与校验" /></a>
</p>

</div>

---

## 30 秒极速开玩（`v2.6.0 Connection`）

<table>
  <tr>
    <td width="33.3%" align="center" valign="top">
      <h4>Windows x64 完整 3D 版</h4>
      <code>CANITY_v2.6.0_win64.zip</code>
      <p><sub>完整解压后运行 <b>CANITY.exe</b>（游戏内显示 <b>2.6.0 Connection</b>），无需安装 Go 或另启服务器。可选纯 CPU 或 Direct3D 11 Combine 双渲染。</sub></p>
      <a href="https://github.com/sakurapipi/CANITY/releases/download/v2.6.0/CANITY_v2.6.0_win64.zip"><strong>下载 14.5 MB →</strong></a>
    </td>
    <td width="33.3%" align="center" valign="top">
      <h4>离线浏览器单文件版</h4>
      <code>CANITY_v2.6.0_web_single.html</code>
      <p><sub>纯单文件 WebAssembly 封装，双击在桌面浏览器即可纯离线单人畅玩（点击画面开启音频），支持本地存档导入导出。</sub></p>
      <a href="https://github.com/sakurapipi/CANITY/releases/download/v2.6.0/CANITY_v2.6.0_web_single.html"><strong>下载 18.0 MB →</strong></a>
    </td>
    <td width="33.3%" align="center" valign="top">
      <h4>静态网页包与校验清单</h4>
      <code>web.zip · build-manifest.json</code>
      <p><sub>解压后打开 <code>index.html</code> 或部署至静态服务器。所有构建产物与解压后 <code>CANITY.exe</code> 的 SHA-256 哈希见发布页清单。</sub></p>
      <a href="https://github.com/sakurapipi/CANITY/releases/tag/v2.6.0"><strong>前往 v2.6.0 发布页 →</strong></a>
    </td>
  </tr>
</table>

> [!IMPORTANT]
> - **单人正式发布，原生联机仍属测试功能（Beta）**：Windows 版同版本玩家可在多人菜单创建或加入局域网普通/无尽房间。本版未提供官方托管公网匹配服务器，暂不支持 Steam 邀请；跨路由器好友房需运营方自行配置 HTTPS 信令目录与 STUN/TURN。网页包仅含单人玩法。
> - **独立存档隔离**：升级前请务必备份旧档。本版沿用测试验证通过的独立目录 `%LOCALAPPDATA%\CANITY-2.60-Final5`，请勿将新版存档覆盖至旧档目录。

---

## 实机 3D 画面画廊

<div align="center">
  <img src="docs/assets/connection-260-gallery.jpg" alt="CANITY 2.6.0 Connection Direct3D 11 实机四宫格画面" width="100%" />
  <br/>
  <sub>Windows x64 Direct3D 11 Combine 实机画面：锈厂漏管积水走廊 · 序章 B-17 机械拉杆 · 2.6.0 嵌墙金属设施与右腕仪表 · 50 节点三途技能网络。</sub>
</div>

---

## 2.6.0 Connection 核心亮点

- **分层探索 × 嵌墙设施 × 气闸中转站**：多楼层路线、嵌墙实体设施（补给柜、锁具面板、藏身柜）与实时气闸中转站贯通一体，均压窗口带来高张力追猎与撤离决策。
- **Windows 局域网 2–4 人合作（Beta）**：房主可创建普通或无尽合作房间，同版本队友在局域网列表一键加入，自由选择 4 名新建模特工角色准备出征。
- **纯 CPU 与 Direct3D 11 Combine 双渲染通道**：在 **「设置 → 显示 → 画面输出」** 中随时切换，或通过环境变量 `CANITY_DEPTH_MODE=cpu|combine` 指定；设备不支持 D3D11 时自动平滑回退至纯 CPU 多线程软光栅（1280×720 迷宫 `4.0 ms`）。
- **七大腐朽主题建筑与三段理智声景**：共鸣井、债务密库、过载信标、生命交易、置换之门、疯狂契约、借来之心各具墙面材质与中理智（30%–79%）专属环境音；理智低于 30% 渐入危急耳鸣与近身声效。
- **深度肉鸽构筑**：4 名特工（`00 无名幸存者` · `01 维修员 程默` · `02 档案员 林岑` · `03 隔离警卫 沈砚`）、50 节点三途局外技能网（幽灵 / 掠夺者 / 反击者）、14 种滚轮切换投掷物、行动风险中枢与 6 大模式（剧情序章 / 经典探索 / 无尽 / 战役 / 每日挑战 / 训练营）。

---

## 引擎架构与实测基准

<div align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="docs/assets/engine-dark.svg" />
    <source media="(prefers-color-scheme: light)" srcset="docs/assets/engine-light.svg" />
    <img src="docs/assets/engine-dark.svg" alt="CANITY 2.6.0 引擎架构与双渲染基准" width="100%" />
  </picture>
</div>

---

## 异常猎手生态与求生反制

| 异常实体 | 感知维度 | 行动规律 | 求生反制 |
| :--- | :---: | :--- | :--- |
| **听声鬼** | 声音 | 双目失明，循着最后听到的声响高速逼近。 | 放轻脚步，或向远处投掷声响诱饵将其引开。 |
| **追光鬼** | 光线 | 移速极快，锁定手电光束与燃烧荧光棒。 | 立刻关灯或躲藏，远抛荧光棒转移其仇恨。 |
| **缚丝蛛** | 蛛网 | 抬起前肢后喷吐束缚网（无直接致死伤害）。 | 前摇瞬间绕墙角断视野；扳手挥击可驱散 30 秒。 |
| **拾荒者** | 金币 | 专盯玩家随身携带金币并伺机夺走。 | 用磁索钩弹打落赃款，记得回收落地钱袋。 |
| **清道夫** | 藏痕 | 调查反复躲藏在藏身点留下的残留痕迹。 | 交替更换藏身点，提前清理旧痕迹。 |
| **守门人** | 移动 | 供电恢复后巡查并封锁撤离路线。 | 保持静止与安静，高档扫描时利用墙体遮挡。 |
| **宝箱怪** | 陷阱 | 伪装为补给箱发动突袭，**无法被击杀**。 | 用回声箭照出原形或扳手敲击试探，靠躲藏甩脱。 |

---

## 键位速查与源码构建

- **常用键位**：`WASD` 移动 · `鼠标 / 右摇杆` 观察（`Home` 回正）· `鼠标滚轮` 切换投掷物 · `F` 手电 · `R` 充电 · `Shift` 冲刺 · `E` 交互 · `G` 扳手蓄力反击 · 按住 `L` 楼层引导 · `1 / 空格` 深入下层 · `2` 确认撤离 · 柜内 `空格` 节奏校准（`Q/W/E/R`）。
- **本地构建（MinGW-w64 GCC + Python 3.12）**：

```powershell
python -X utf8 tools/build_sources.py --check
python -X utf8 tools/build_validate.py
```

---

## 许可证

本项目采用 **[MIT + NO CLAUDE License (MITNC-1.0)](LICENSE)** 协议发布，详见 [LICENSE](LICENSE)。

<div align="center">
  <br/>
  <a href="https://github.com/sakurapipi/CANITY/stargazers"><img src="https://img.shields.io/github/stars/sakurapipi/CANITY?style=social" alt="点亮 Star" /></a>
  <br/><br/>
  <sub><a href="#readme-top">↑ 回到顶部</a> · <a href="README.md">双语主页</a> · <a href="README.en.md">English</a></sub>
</div>
