# CANITY 音乐模块与接口协议 v1

Windows 的音乐调度由 `src/music.c` 管理，浏览器由 `src/music_web.c` 管理。两者共用 `include/music_route.h` 中的场景规则。Windows 音效库在 `src/audio_bank.c`，设备与混音在 `src/audio.c`。

正式包自带配乐文件。缺少文件时可回退到内置程序曲。

## 以后放入音乐的方法

在 `canity.exe` 旁新建 `music` 文件夹。支持以下文件名，优先读取 MP3，同名 MP3 不存在时读取 WAV：

| 文件名 | 场景 |
|---|---|
| `menu.mp3` / `menu.wav` | Windows 缺少探索曲时的菜单备用曲 |
| `explore.mp3` / `explore.wav` | 主菜单、探索及探索小游戏 |
| `chase.mp3` / `chase.wav` | 追逐状态下的校准谱面 |
| `safe.mp3` / `safe.wav` | 商店／安全屋界面 |
| `victory.mp3` / `victory.wav` | 成功撤离 |
| `defeat.mp3` / `defeat.wav` | 失败 |

默认优先用内置解码器将本地 MP3/WAV 混入音乐总线，无法解码时尝试 Windows MCI，再回退内置程序曲。未配置文件的场景也有程序曲回退（内置胜利/失败例外，原有静默设计不变）。

### 2.54 的场景与理智

- 标题界面使用探索小游戏的 `explore.mp3`，忽略上局理智和房间。正常探索和追逐共享同一播放位置，校准小游戏按当前谱面切换。
- 理智 ≥60% 时播放原曲。30% 至不足 60% 时根据脚下材质播放七种房间环境音之一。低于 30% 时使用危机曲和耳鸣。
- 跨界需持续 240 毫秒，切乐平滑；不会因为卡在 59.9%/60% 来回抖动而不断重播。30% 仍属中档，60% 已恢复平静。怪物脚步、方向提示及界面音不走音乐总线，不会被音乐音量滑杆静音。
- 标题、商店/安全屋、胜败保持原场景。校准小游戏临时使用自己原有的谱面曲，退出后恢复正常配乐；主动静音或暂停不会被自适应配乐覆盖。


## 内置程序化配乐（备用）

`src/music_proc.c` 移植自 `canity-music/horror3.c` 的合成引擎，四个 composer 的音符数据保持原样。它不生成 WAV、不读文件，而是在音频线程里按 1024 帧一块实时合成，输出 22050Hz 立体声交给 `audio.c` 统一混音。

| 场景 | 内置曲目 | 说明 |
|---|---|---|
| 主菜单 | Lull | 音乐盒开场，逐渐走调 |
| 探索 | Hollow | A 小调两段式和弦，旋律不规整 |
| 追逐 | Fracture | E 小调，4 秒和弦推进 |
| 商店／安全屋 | Crawl | 深海 drone，压力最低 |
| 成功撤离 | 静音 | 只留音效，避免结算界面音乐压过提示音 |
| 失败 | 静音 | 只留音效 |

所有曲目都是无缝续写的：每一圈的音符带绝对时间，上一圈结尾的长音会自然盖进下一圈开头，而不是在圈尾截断，所以循环处没有接缝，也不需要交叉淡化。场景切换先淡出 0.8 秒，再重置合成器并淡入 1.2 秒；暂停和压低音量由 `MusicTick` 的增益平滑统一处理。

`CANITY_MUSIC=builtin` 可强制只用内置曲目，`CANITY_MUSIC=files` 优先读取随包文件；缺文件仍使用程序曲回退。

## 模块协议

```mermaid
flowchart LR
  Game[游戏场景／暂停／事件] --> Director[music.c 音乐调度]
  Director --> Local[本地 MCI 播放器]
  Director --> Builtin[内置合成器 music_proc.c]
  Director --> Steam[Steam 适配器]
  Director --> SIM[未来 SIM 适配器]
  Steam --> Zone[steam_zone.c]
  FX[audio.c 音效] --> Mixer[audio.c 立体声混音]
  Builtin --> Mixer
  Mixer --> Output[系统音频输出]
  Local --> Output
```

统一接口：

- `MusicSetScene`：主菜单、探索、追逐、安全、胜利、失败。
- `MusicSetTrack`：为场景设置 UTF-8 文件路径。
- `MusicSetMasterVolume`：音量范围 0～1。
- `MusicSetPaused`：暂停／恢复，已接游戏暂停和最小化。
- `MusicDuck`：限时降低音乐音量，恢复时平滑回升。
- `MusicNotify`：出口、被抓、成就等重要事件。
- `MusicTick`、`MusicShutdown`：每帧更新和资源释放，已接主循环。

本地文件曲目会循环播放；内置曲目会无缝续写。重要事件可以降低音乐音量，为提示音留空间。

内置配乐是 `MUSIC_BUILTIN` provider（编号追加在枚举末尾，旧编号不变）。真正的声音在音频线程生成，主线程与音频线程之间只通过两个原子变量（场景、增益）交接，不持有 `audio.c` 的混音锁，也不会在音频线程回调里重入 `Music*`。

## 接入 SIM

`MusicProvider` 是版本化回调表；当前协议号为 `MUSIC_PROTOCOL_VERSION = 1`。实现 `play`、`stop`，按需提供 `pause`、`gain`、`scene`、`tick`，注册后启用：

```c
MusicProvider adapter = {
    MUSIC_PROTOCOL_VERSION,
    SimMusicPlay, SimMusicStop,
    SimMusicPause, SimMusicGain,
    SimMusicScene, SimMusicTick
};
MusicRegisterProvider(MUSIC_SIM, &adapter, simContext);
MusicUseProvider(MUSIC_SIM);
```

这里的 `SimMusic*` 是未来 SIM 系统实现的函数，本次不假定 SIM 的内部技术。未注册或协议不兼容时，启用会失败，现有播放源保持可用。自动测试已用模拟 SIM 适配器验证播放、场景、音量、压低恢复、暂停恢复及关闭。

回调均在主线程执行，不得阻塞，也不得在回调里重新进入 `Music*` 调度接口。适配器管理自己的解码资源；音乐模块管理场景、音量和暂停状态。

## Steam 的边界

Steam 专区仍是唯一直接操作 Steam API 的模块。音乐模块通过它的封装使用 Steam 播放器，只有先前正在播放的音乐才会被临时暂停；恢复只针对本模块造成的暂停。

本地版默认不启用 Steam，不要求安装 Steam 或携带 Steam DLL。Steam 线上联调还需要对应 App ID、运行库和后台成就／云存档配置。不能把本地接口测试当成 Steam 线上验收。

参考：[Microsoft MCI 播放命令](https://learn.microsoft.com/en-us/windows/win32/multimedia/play)、[MCI 音量命令](https://learn.microsoft.com/en-us/windows/win32/multimedia/setaudio)、[Steam 成就接口](https://partner.steamgames.com/doc/api/ISteamUserStats)、[Steam Cloud](https://partner.steamgames.com/doc/features/cloud)。
