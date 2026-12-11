# CANITY 2.53 正式版 · v2.5.3

## Windows x64

- 纯 CPU 模式并行绘制三角面、手电阴影和画面缩放。保持 2.53 试玩版的内部渲染分辨率、模型和阴影精度。
- GPU Combine 通过 Direct3D 11 绘制立体场景，CPU 处理游戏逻辑、界面和后期效果。部分机型可能不支持 GPU Combine，设备不可用时会回退到 CPU。
- 两种模式共享 10 组怪物原型、四档共 40 个 Blender 模型，加入立体门、家具、藏身处、手持物和动态阴影。鼠标或右摇杆可上下观察约 80°，Home 回正。
- 相比 2.52，四档猎手移速分别乘以 0.96、1.00、1.02 和 1.04，保留原有上限及训练模式速度。投掷与交互判定不随俯仰改变。

完整解压 Windows 压缩包，保留 music 文件夹。双击 canity.exe 沿用原存档，格式为 v47，建议升级前备份。要继续 2.53 试玩进度，请选「纯CPU启动.cmd」或「GPU Combine 启动.cmd」，两者共用独立目录 %LOCALAPPDATA%\CANITY-2.53-Local。Windows 包未签名。

## 纯 CPU 性能对比

本机以 1280×720 输出、每组 60 帧、固定种子和相同俯仰轨迹测试。与 2.53 试玩版相比，迷宫平均渲染耗时从 17.4 降至 4.0 毫秒，三怪同屏开灯从 36.1 降至 8.1 毫秒，关灯从 27.8 降至 5.9 毫秒。三组画面采样校验值一致。仅测 Render3D，不含游戏模拟及显示等待，实际帧率随设备和场景变化。

## 浏览器

网页压缩包供静态服务器部署，单文件 HTML 可直接打开。浏览器保留经典渲染，三维场景与本次多线程优化适用于 Windows。

## English

CANITY 2.53 Final adds multithreaded CPU scene rendering and a Direct3D 11 GPU Combine path on Windows. Both use the same 40 monster variants, 3D environments, dynamic flashlight shadows and vertical camera. Press Home to recenter. GPU support varies by device. CPU fallback is available.

Extract the unsigned Windows x64 package with its music folder intact. Launch canity.exe to use existing v47 saves. Both optional CMD launchers use the separate 2.53 preview profile. The web downloads retain classic rendering. The performance figures above measure rendering only on one computer.
