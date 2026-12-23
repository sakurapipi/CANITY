# CANITY 2.53 | 本地翻新候选

这是从 Windows 正式标签 `v2.5.3`（`c2938816`，存档 v47）分出的本地版本。没有覆盖旧安装，也没有推送 GitHub；内部版本号不变，具体来源请看本包 `build-info.json` 的完整提交。

**开始试玩**：先完整解压，双击 **开始游戏.bat**，或选择 **Local-Combine.cmd / Local-CPU.cmd**。这三个入口和直接双击本地 EXE 都默认使用同一独立本地存档，不载入正常版/旧预览版进度；显式指定的测试目录仍有效。选择 Combine 后，请在「设置 → 显示 → 画面输出」核对实际后端；不能仅凭选项文字推断 GPU 已启用。

**核验重点**

- 在同一场景切换两种后端：CPU 保留经典界面并提升可读性，Combine 采用局内新面板；两者的界面都应忠实反映真实的灯光、追击和交互状态。
- 怪物重塑以旧风格恢复第一眼的恐怖轮廓，不以单纯调暗画面代替；比较十个原型的四个档次、图鉴资料以及动态攻击预警。
- 保留三章序章和二十步训练课程。新手必须亲自走完原有操作；领取毕业启动金限每档一次。没有要求用户开新正式存档。

**测试含义**：发行脚本的构建、原生受控玩法检查、实际渲染与截图、真实窗口存读各自证明不同的事。自动验收不等于完整实玩，也不等于每只怪物玩过。软硬件、存档、精确 commit 和未测项目以本轮验收记录为准。浏览器不是本地 Windows 3D 包。

开发者复测命令（Windows、MinGW GCC/windres）：

1. `python -X utf8 tools/build_validate.py --local-renewal`
2. `python -X utf8 tools/coupling_gate.py --baseline docs/coupling_gate_baseline.json`
3. `python -X utf8 tests/plan20_preview_ui.py`
4. `python -X utf8 tools/qualification/check_renewal_integration.py C:\temp\CANITY-renewal-evidence-new` （目标必须是尚不存在的目录。D3D11 不可用应记录未通过，不当作 GPU 成功。）

使用 `tools/package_playable.py --local-renewal` 为本地候选生成隔离存档启动器；不带该参数的常规打包保持原样。
