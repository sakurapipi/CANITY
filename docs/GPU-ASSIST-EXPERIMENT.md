# CANITY 2.5.2：GPU 辅助呈现实验（Windows，本地）
这是一份单独的技术实验，基于 **Fieldbook 23ad5e6**，不是最新游戏修复合集，**不含本轮新帮助页、怪物外形与房间性能补丁**。请保留整个目录。双击 **Start GPU Auto.exe** 或 **Start CPU Only.exe**；两者共享本目录的 TestProfile，不读取正式存档，不连接 Steam。可随时退出改用 CPU 启动器。

- 默认游戏仍是 CPU 光栅化。实验只把已经画好的帧上传给真正的 D3D11 硬件，将画面缩放、合成黑边、再提交窗口。它不把房间光线、怪物、贴图生成或游戏逻辑搬到 GPU。
- 在 GPU Auto 中，窗口标题会显示当前路径。**CPU (native 1:1)**：渲染和客户区尺寸完全相同，额外上传整个帧没有稳定收益，继续使用原 CPU 路径。**D3D11 assist**：有缩放或黑边且已创建硬件设备。**CPU (GPU unavailable)**：驱动或硬件失败，立即回 CPU，直到下次启动不再尝试。CPU Only 不探测 GPU，保留原始窗口标题。无需 NVIDIA 专有组件，也不使用 WARP 软件渲染器。
- 不改渲染分辨率、画质档或帧率设置；不强制垂直同步或锁帧。屏幕、系统合成器和驱动仍会限制真实可见帧率。首次激活 D3D11 在这台机器约 **0.16–0.33 秒**，是一次性初始化，不能把这个启动停顿说成“更稳”。
- 自适应保守保留原生 1:1 路径，是刻意的。最适合对比的场景是同样本机/同存档/同路线、窗口或输出需要拉伸；本机 2K 原像素满屏不会切到 GPU。窗口缩放仍为最近邻，避免 UI 文本发糊。

## 验证（WCG66，2026-12-11）
Direct3D 设备返回 NVIDIA GeForce RTX 4060 Laptop GPU，PCI 10DE:28A0、flags=0、feature level 11.0。无驱动回退使用缺失运行库注入；运行中丢设备使用失败路径模拟，非物理拔卡；随后从隔离的真实 Win32 窗口读取刚由 GDI 画出的指定色点，两条都对。软件与远程适配器均拒绝。原生、带黑边、2 倍放大、非整数放大、2K 对半缩小和非整数缩小六组共 **17,777,322 个 RGB 像素**与 GDI 逐像素一致（包含黑边和方向）。

隔离桌面的 p95 毫秒，GPU 提交后用事件等待 GPU 工作实际完成，对照 GDI 调用+flush。表中为最终整数取样着色器两次运行的范围，每场景 80、96 帧；它们是**呈现层**时间，不是整局或显示器 FPS。

|源与输出|探针硬件 p95|原 GDI p95|实验策略|
|---|---:|---:|---|
|2560×1440 → 2560×1440 原像素|2.96–3.77|2.89–3.47|CPU 原像素|
|2560×1440 → 2560×1800 带黑边|3.58–3.67|4.63–5.51|可用 GPU|
|1280×720 → 2560×1800，内容放大 2 倍|0.61–0.72|6.39–6.56|可用 GPU|

独立目录的两个启动器都通过私有桌面实际游戏启动/退出测试：Auto 从原生 CPU 切到 D3D11 缩放，CPU Only 保持原路，两者正常退出。

私有桌面无法真正输出到显示器，DXGI 会报告遮挡；探针强制完成真实 GPU 上传/合成/读回，并非把跳过绘制算作成功。另用从未显示且不会获取焦点的窗口验证正常 DXGI Present 执行、返回 S_OK，但同样不是实屏验收。未测低端独显、核显或实物无 GPU 电脑。不能据此保证主题房间、怪物密集场景的整局帧时间，尚不建议取代默认发行包。

## 复现与技术依据
构建：`python tools/build_validate.py --build-only`；独立实验包：`python tools/package_gpu_experiment.py`。测试编译命令见 `tests/test_gpu_present_native.c`；传 `80` 运行私有桌面组，`80 hidden` 运行严格隐藏窗口组。使用与游戏一致的 Windows 1ms 计时请求。低层点采样着色器源码及确定性再生成工具：`tools/build_present_shaders.py`。运行时不需要着色器编译器。所有 GPU 资源均可在同一窗口降级释放；特意保留 DXGI blt 模型，因为 flip 模型第一次成功 Present 后，即使销毁交换链也不能在同一个 HWND 恢复 GDI。

微软文档：[D3D11CreateDevice](https://learn.microsoft.com/windows/win32/api/d3d11/nf-d3d11-d3d11createdevice)、[DXGI 交换效果与 GDI 互操作](https://learn.microsoft.com/windows/win32/api/dxgi/ne-dxgi-dxgi_swap_effect)、[Present 与遮挡返回值](https://learn.microsoft.com/windows/win32/api/dxgi/nf-dxgi-idxgiswapchain-present)。
