# CANITY 2.55 正式版 · v2.5.5

## 右腕宝箱探测器

右腕仪表只探测以玩家所在格为中心的 **9×9** 区域，优先指向带锁宝箱。解锁后自动指向下一只，范围内没有目标时收起指针。躲藏成功不再弹字幕，被目击时仍会警告。

- 表带沿袖口环绕，缩小的表盘跟随挥动。红针提示转向，青灯表示正对目标，琥珀灯提示目标在身后。
- 探测范围按所在格向前后左右各延伸 4 格，包含四个角。表盘显示直线方位，墙后目标需要自行找路。
- 修复换层后宝箱误继承上一层宝箱怪或空壳标记的问题，避免干扰每日挑战的宝箱生成和腕表指向。
- 箱灯随距离衰减，正常情况下超过 3.6 格熄灭，雾中和停电时范围更小。

## 探索、声音与交互

- 听声鬼、追光怪可斜向寻路，转弯会检查身体与墙角、家具之间的空隙。守门人、拾荒者和收集者也会选择可通过的斜向捷径。
- 灯具可常亮、损坏或间歇闪烁。部分损坏灯具伴随火花。悬梁会断裂、缺失或松动。关闭「理智特效」可停止新增的闪动、火花和摆动。
- 引诱人偶增加缝线、发条和扬声器，吸声胶囊增加消声栅与指示灯。进入吸声区时背景声变轻，危险提示保持可辨。
- 理智值达到 80% 播放主菜单经典曲。30% 至不足 80% 保留七种房间环境音。低于 30% 叠加危机曲与耳鸣。怪物接触加入撞击与嘶吼，开锁与手电充能使用不同反馈，均使用现有音库。
- 移除主菜单插画说明条和回车提示。密码锁数字正确时亮青框与白色卡位标记同时亮起。节律校准预读时间从 1.05 秒逐步收紧到 0.75 秒，奖励照常发放，结束时不再显示收益字幕。

## Windows 与浏览器

首次启动默认无边框全屏、自动分辨率和最高画质，保留已保存的设置。自动模式内部渲染上限约 369 万像素，16:9 对应 2560×1440。CPU 软光栅仍受 960×720 上限约束。画面放大改用平滑插值，移除固定棋盘纹。

Windows x64 包未签名。请完整解压并保留 music 文件夹，双击 canity.exe 继续使用 v47 正式存档。试玩目录不会自动覆盖正式档。支持 CPU 和 GPU Combine，部分设备不支持 D3D11。网页版沿用经典渲染，原生三维腕表与场景细节仅在 Windows 版提供。单文件 HTML 可离线打开，点击游戏启用音频。

## English

The new wrist meter scans a **9×9** area centred on your tile. Locked chests take priority. After unlocking, the needle moves to the next nearby chest and disappears when none remain. Hiding no longer displays the routine confirmation, while witnesses still trigger a warning. Fresh floors now clear stale mimic and shell flags to keep daily chest generation consistent.

The Windows edition adds a fitted wrist strap, distance-limited case lamps, damaged fixtures, sparks, loose beams and revised decoy and acoustic models. Turn off Sanity FX to stop the new flicker and sway. Auto resolution follows your display up to a QHD pixel budget. Existing settings take priority. The browser uses the classic renderer.

Directional movement now includes safe diagonal shortcuts. Sanity at 80% or above uses the menu track. Room ambience continues below 80%, joined by the crisis score and tinnitus below 30%. Calibration scrolls faster without changing music timing or payouts.

Extract the unsigned Windows x64 ZIP with music/ intact. Launch canity.exe for existing v47 saves. GPU Combine requires compatible D3D11 hardware. The standalone HTML works offline after a click to enable sound.
