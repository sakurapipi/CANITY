# CANITY 2.54 正式版 · v2.5.4

## 声音

- 主菜单播放探索小游戏原曲。进入设施时沿用同一条音轨，追逐状态改变不会反复重播开头。小游戏仍按自己的谱面播放。
- 理智值 ≥ 60% 时使用原曲，30% 至不足 60% 时按所在房间切换环境音，低于 30% 时保留危机曲与耳鸣，并加入三组错拍惊吓。
- 七种环境音分别取自石窟渗水、钢室重门、画廊木梁、病房推车、冰窖开裂、锅炉泄压和血肉收缩的声音设计。
- 听声鬼与追光怪保留两种不同的笑声。相对上一轮本地试玩版，两者的播放增益从 0.94 调到 0.752，降低 20%。保留音色、节奏和触发范围。
- 将音效资源、背景音乐和输出设备分开管理。Windows 版增加设备停滞和写入失败后的恢复处理。

## 画面与操作

- Windows 版更新 30 套高阶怪物模型和对应图鉴，收拢人形怪的中轴。七类墙面分别呈现破砖、翘起钢板、残画、脱落搪瓷、裂冰、漏管和动态肉膜。
- 右下角投掷栏加入 14 种图标。滚轮选择有库存的物品，立即生效，地图会为图标留出空间。
- 重做六种锁具和节奏校准的面板细节，保留原有解谜规则。菜单仍能通过标记数量区分四档威胁。

## 下载与存档

Windows x64 请完整解压，保留 music 文件夹，双击 canity.exe 沿用正式版 v47 存档。升级前建议备份。两个 CMD 启动器继续使用独立的 %LOCALAPPDATA%\CANITY-2.53-Local 试玩目录。Horror 4 本地测试档不会自动覆盖正式档。

支持纯 CPU 和 CPU + GPU Combine，部分设备不支持 D3D11，可使用纯 CPU。Windows 包未签名。网页版沿用经典渲染，首次点击游戏画面后启用音频。单文件 HTML 可离线打开，网页 ZIP 适合静态服务器部署。

## English

The main menu now plays the exploration minigame recording. Seven soundscapes follow the room at 30–59% sanity. Below 30%, the crisis score adds three new accents. Both proximity laughs retain their original timing and timbre with 20% less gain than the last local build.

Use the mouse wheel to switch throwables. Windows adds 30 revised higher-tier creature models, seven wall treatments and new instrument details for puzzles. Keep the music folder next to canity.exe and launch it directly to continue v47 saves. The optional CMD launchers keep the separate 2.53 preview profile. The Windows build is unsigned. The browser edition retains classic rendering. Click the game to enable sound.
