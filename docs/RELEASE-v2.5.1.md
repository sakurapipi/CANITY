# CANITY v2.5.1

[简体中文](#简体中文) · [English](#english)

## 简体中文

### 更新内容

- 改进存档槽、备份和读档恢复。道具购买写入失败时会回滚，避免扣款后丢失购买结果。
- 修复每日挑战重复发奖和结算丢失金币的问题，并在确认撤离前重新检查通电出口的状态。
- 修复 Windows 输入法拦截游戏快捷键的问题。改进缩放后的地图和 HUD、Web 键盘焦点与手机触控。

### 存档升级

v2.5.1 使用 v47 存档格式。Windows 和网页版继续使用 v2.5.0 的原有槽位。升级 v46 时，游戏会先保存原始字节的副本，正在进行的经典和每日对局可以继续。若要退回 v2.5.0，请使用升级前的副本。网页版清理浏览器数据前请先导出存档。

### 下载

- **Windows ZIP** · 完整解压后运行 `canity.exe`，保留同目录下的 `music/`。
- **Web ZIP** · 解压后通过 HTTP 服务访问。
- **单文件 HTML** · 内嵌游戏和配乐。手机也可以直接访问线上版。
- **构建清单** · `build-manifest.json` 记录源码提交和附件 SHA-256。
- [网页版与手机试玩](https://sakurapipi.github.io/CANITY/)

## English

### What's new

- Improved save slot selection, backup rotation, and recovery. Purchases roll back if the game cannot save them.
- Fixed duplicate Daily Challenge rewards and lost gold at settlement. The game checks the powered exit again before confirming extraction.
- Fixed Windows IME interference with game shortcuts. Improved map and HUD scaling, browser keyboard focus, and mobile touch controls.

### Save migration

v2.5.1 uses the v47 save format. Windows and Web keep the existing v2.5.0 save slots. The game archives the original v46 bytes before upgrading. Active Classic and Daily runs can resume. Use a pre-upgrade copy if you return to v2.5.0. Export Web saves before clearing browser data.

### Downloads

- **Windows ZIP** · Extract the complete archive and run `canity.exe` with the included `music/` folder beside it.
- **Web ZIP** · Serve the extracted files over HTTP.
- **Standalone HTML** · Includes the game and music. The online build is also available on phones.
- **Build manifest** · `build-manifest.json` records the source commit and SHA-256 checksums.
- [Play online](https://sakurapipi.github.io/CANITY/)
