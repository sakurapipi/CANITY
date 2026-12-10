# 存档：写入、恢复与迁移

`include/save.h` 定义候选格式（当前 v47）和 `SaveBlob`。运行态、磁盘布局和游戏版本号是三件不同的事：单纯清理代码，不应改变存档格式。

| 改动 | 从哪里看 |
|---|---|
| 对局状态该保存哪些、回菜单后如何续局 | `src/save.c` 的写入、恢复及 `keepPendingRun` 路径；核对相应业务域的读取和恢复接口。 |
| CSAV 信封、校验、事务性写入 | `src/save/save_container.c`、`save_validate.c`、`save_transaction.c`；底层文件读写见同目录的 `save_backend.c`。 |
| 旧版本载荷与预览版导入 | `src/save/save_legacy.c` 与 `src/save.c` 的迁移调用点；Windows v46 导入边界另见 `tools/import_plan20_profile.py`。 |

## 不能破坏的约束

- 扩展现有追加式布局时保留旧字段偏移；明确缺失尾部字段的默认语义。旧版本号不是成功读取或安全迁移的证明，不得仅修改版本号就放行。
- 候选版导入工具只复制**已结束对局**的 v46 Windows 档到独立目录，原件只读。源程序结束在途局后才能走此入口。首次加载的格式校验和迁移由游戏执行；不能把“复制成功”当作迁移验收。
- 对有价格或等级变动的迁移，用原始旧等级计算补偿，再按新规则裁剪。重开不得重复发放，失败不能覆盖原始档。恢复菜单中的待续对局时，不能丢失随机流及已保存的活动状态。
- 区分交易成功与内存状态改变。写入、重新读取、再次启动及失败回退都要用**隔离测试档**验证，不使用玩家目录。

## 回归证据

`tests/domains/test_save.c` 和 `tests/domains/test_candidate_save.c` 覆盖基础与候选存档行为。真实旧版本夹具、构造的布局契约样本及各自局限见[存档夹具说明](../../tests/fixtures/saves/README.md)。导入工具另有 `tools/tests/test_import_plan20_profile.py`。通过构造档测试不等于证明所有历史档或所有在途局均可迁移。
