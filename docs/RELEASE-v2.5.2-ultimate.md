# CANITY 2.5.2 终极版

## 下载与兼容性

- **Windows x64** · 完整解压后运行 `canity.exe`，保留同目录的 `music/`。Windows 包未签名。存档格式为 v47，升级前请备份 `%LOCALAPPDATA%\CANITY\saves` 或自定义存档目录。
- **Web ZIP** · 解压后从静态 HTTP 服务进入 `index.html`。**单文件 HTML** 包含游戏及配乐，也可用浏览器直接打开。浏览器清理数据前请先导出存档。
- **Windows 支持 CPU 与 GPU Combine 双模式。** 默认 CPU，GPU Combine 可在「设置 → 显示 → 画面输出」中启用。在兼容的 Direct3D 11 设备上加速部分墙面。部分机型可能不支持 GPU Combine，可回退到 CPU。实际 GPU 硬件覆盖仅 RTX 4060 Laptop。其他显卡和实体手机的兼容性仍待实机验证。

## 验证与附件

- `validation-report.json` 记录实测范围、结果和未覆盖项。 `build-manifest.json` 与 `SHA256.txt` 记录各产物的 SHA-256。
- 本版把 Windows 自动验证、Web 多文件包和单文件包恢复到正式发布流程口径。验证覆盖启动、存读档、旧档迁移、输入与界面、窗口和分辨率、渲染与回退等已测路径。
- 解耦闸门给已公开的 2.5.2 中四项现有架构超限登记了固定上限。它们仍高于目标预算，后续增加或恶化会继续阻断验证。

## English

Extract the unsigned Windows x64 build and run `canity.exe` with its `music/` directory intact. The Web ZIP uses an HTTP server, and the standalone HTML includes the game and music. Back up v47 saves before upgrading.

Windows supports CPU and GPU Combine modes. CPU is the default. GPU Combine accelerates eligible walls on compatible Direct3D 11 devices. Some systems may not support GPU Combine and can fall back to CPU. Physical GPU tests were limited to an RTX 4060 Laptop. See the validation report for browser coverage and untested systems.
