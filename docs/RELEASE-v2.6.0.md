# CANITY 2.6.0 · Connection

**发布标签 / Tag**：[`v2.6.0`](https://github.com/sakurapipi/CANITY/releases/tag/v2.6.0) · **游戏内版本显示**：`2.6.0 Connection` · **状态**：单人正式发布 / Windows 原生联机测试（Beta）

---

## 1. 版本亮点

- **单人探索完整闭环**：打通分层空间、嵌墙实体设施、实时气闸中转站与全新特工角色模型；Windows x64 完整保留 **纯 CPU 多线程软光栅** 与 **Direct3D 11 GPU Combine** 双渲染模式。
- **Windows 原生合作模式（Beta）**：房主可在多人菜单创建普通或无尽房间，同版本玩家通过局域网大厅加入、选择角色并准备开局。
- **离线单文件网页版**：提供自包含的 `CANITY_v2.6.0_web_single.html`（`18.04 MB`），桌面浏览器直接打开即可单人离线畅玩；同时附带可部署的 `CANITY_v2.6.0_web.zip`。

---

## 2. 发行产物与 SHA-256 校验

| 文件名 | 用途 | 大小 | SHA-256 |
| :--- | :--- | :---: | :--- |
| [`CANITY_v2.6.0_win64.zip`](https://github.com/sakurapipi/CANITY/releases/download/v2.6.0/CANITY_v2.6.0_win64.zip) | Windows x64 正式包（解压运行 `CANITY.exe`） | `14.54 MB` | `f94bec51fce39bdd83b033333adcdae6fee8a319b0ef5f5bfd357f0954ae4b47` |
| [`CANITY_v2.6.0_web_single.html`](https://github.com/sakurapipi/CANITY/releases/download/v2.6.0/CANITY_v2.6.0_web_single.html) | 浏览器单文件离线版（纯单人） | `18.04 MB` | `8b4326b360b709a13764ca757dff440ab23ca331f9e7eda89e3a5f39fc084a74` |
| [`CANITY_v2.6.0_web.zip`](https://github.com/sakurapipi/CANITY/releases/download/v2.6.0/CANITY_v2.6.0_web.zip) | 静态网页部署包（含 `index.html` 与许可） | `9.24 MB` | `e3af428351b57275e5cd5e3ee78fa35a883af784e4698fd8d59e919f645e1563` |
| `CANITY.exe`（解压自 win64.zip） | Windows x64 主程序 | `31.50 MB` | `246b863fec0ddaf1344e64b5af06a908d3c5836102b4d3dd08336fb45717deed` |
| [`build-manifest.json`](https://github.com/sakurapipi/CANITY/releases/download/v2.6.0/build-manifest.json) | 完整构建溯源与 SHA-256 校验清单 | `1.69 KB` | `9629012140d3e5af34d37bbbad71d9b794f942fc6fbbf740e80443f832742580` |

---

## 3. 兼容与已知边界

- **独立存档目录**：本版沿用测试通过的独立存档目录 `%LOCALAPPDATA%\CANITY-2.60-Final5`。升级前请备份旧档，切勿将新版存档覆盖到旧版路径。
- **合作联机边界**：无需安装 Go 或额外开启服务器即可进行局域网合作，各端须使用相同版本。本版不包含默认上线的官方公网匹配服务，Steam 邀请未启用；跨路由器好友房需运营方配置 HTTPS 信令目录及 STUN/TURN。本机多进程测试不代表两台真机或跨运营商网络实测验收。
- **离线浏览器包**：纯单人游玩，不包含原生多人联机功能。
