# 模块卡片与修改入口

先定位状态由谁写，再决定改哪些文件。模块卡用于找入口；签名和调用关系以当前检出版本为准。旧重构记录里的行数是当时的快照，不是今天的预算，也不能证明模块已经解耦。

## 从哪里读起

| 要改的行为 | 先看哪里 |
|---|---|
| 每帧执行顺序、提前返回 | `src/game.c` 负责协调；先查 `include/loop_api.h` 及相应域的实现。不要让新模块包含 `game.h`。 |
| 界面或渲染 | [UI](ui.md)、[渲染](render.md)、[精灵](sprites.md)、[本地化](localization.md)。`src/ui.c` 和 `src/render.c` 是入口，具体功能另见 `src/domain/ui/` 和 `src/domain/render/`。 |
| 持久化、经济与角色成长 | [存档](save.md)、[商店](shop.md)、[技能](skills.md)。先找状态所有者；磁盘格式和运行时状态不是同一套接口。 |
| 房间、路线与关卡 | [房间](rooms.md)、[主题房间](map_rooms.md)、[舱门](hatch.md)、[坍塌](collapse.md)、[阶段](phase.md)。 |
| 遭遇与交互 | [感知](detect_alert.md)、[威胁提示](threat_telegraph.md)、[进化](evolution.md)、[难度](difficulty.md)、[守门人](warden.md)、[宝箱](lockbox.md)、[投掷](throwing.md)。 |
| 回归测试 | 查 `tests/test_runtime.c` 的调度入口及 `tests/domains/` 中对应域的用例；不要把所有新用例都堆回入口。 |

## 如何检查边界

从仓库根目录运行：

```text
python -X utf8 tools/partition_check.py
python -X utf8 tools/coupling_gate.py --baseline docs/coupling_gate_baseline.json
python -X utf8 -m unittest discover -s tools/tests -p test_partition_check.py
```

- 第一条检查 5 类分区规则。S5 允许 `src/game.c` 和测试引用 `game.h`；生产源文件、头文件和包含片段都不能绕过这个边界。检查覆盖字面量 include，不等同于解析预处理宏或分析全部共享状态。
- 第二条对照现行预算和基线。行数或 include 数量只用来定位风险；实际改动应让读写职责更清楚，不要为过门禁而压行或抬高预算。
- 增加或迁移职责时，顺手更新对应卡片的入口、允许的状态写入和应跑的测试。提交流程见[修改检查清单](../TASK_CHECKLIST.md)。
