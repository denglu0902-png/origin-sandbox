# 接着做《起源》

作者暂时暂停开发，暂时无法承诺审查周期。欢迎从下列任务选一项，在自己的 Fork 上改动，提交 Pull Request。也可以独立维护一个分支，并在 Issue 中留下方向、版本和进度。请勿上传账号、个人存档、整份运行日志或没有再分发许可的资产。

## 首批可接手任务

| 方向 | 最小改动与验收办法 |
| --- | --- |
| 第一次试玩 | 参照 [工坊练习场](README.md) 烧两块砖。记录第一次找不到按钮或不知道在等什么的那一步。注明分辨率、窗口模式、当前天气、供料和收货容器。先提一处文案或布局改进即可。 |
| 规则测试 | 给 [Tests/Systems.cpp](Tests/Systems.cpp) 增加一个边界用例。让两座窑尝试向只剩一个空位的车交货，检查只装入一件、另一件仍能取走。腾出空位后重新装车，总件数须守恒。 |
| 编辑器启动 | 在未改动的工程上复查编辑器启动时的自动化条件报错。记录最小启动参数、引擎小版本和第一处错误。区分项目代码、插件和编辑器自身触发的断言，避免直接屏蔽错误。 |
| 电机接工坊 | 先用纯 C++ 写一个带电机的工序测试。供电正常才推进，断电和堵转要保留原料与进度，恢复后只产出一次。先验证规则，再把设备放入世界。 |
| 存档与运输 | 用临时测试槽复查跨区推车、满箱、途中退出和坏档回退。对比离开前后物件的编号、数量、位置和加工进度。 |

## 从哪个文件开始

| 想改什么 | 入口 |
| --- | --- |
| 按键、动作、双手 | [动作和姿态定义](Source/Origin/OriginInput.h) · [输入分发](Source/Origin/OriginInput.cpp) · [操作菜单](Source/Origin/QuickOptions.cpp) |
| 木料与装配 | [切料](Source/Origin/Wood.h) · [定位](Source/Origin/StockPanel.cpp) · [面配合](Source/Origin/Mating.cpp) |
| 重力和破坏 | [承重](Source/Origin/StructureLoad.cpp) · [断裂](Source/Origin/Fracture.h) · [滚动](Source/Origin/RollingTimber.cpp) · [泥墙](Source/Origin/ClayCollapse.cpp) |
| 分区与存档 | [分区移动](Source/Origin/RegionTravel.cpp) · [存档结构](Source/Origin/WorldRecord.h) · [保存](Source/Origin/WorldSave.cpp) |
| 生产和运输 | [配方](Content/Rules/Origin.json) · [工坊](Source/Origin/Workshop.h) · [货物](Source/Origin/Cargo.h) · [时间天气](Source/Origin/WorldTime.h) |
| 机械 | [电机模型](Source/Origin/MotorDrive.h) · [试转和导入说明](docs/Motors.md) · [电机测试](Tests/Motor.cpp) |

## 提交前

1. 用一个可以复现的操作说明变化。行为调整请先写小测试，说明是否改变旧存档、材质或操作方式。
2. 在项目根目录用 PowerShell 7 跑 `.\Tests\check.ps1`。没有装 UE 也能测试砍伐、材料、运输和电机等规则。改到界面或存档后，请按 [README](README.md) 构建并运行相关回放。写清哪些没有跑过。
3. 请保留 `EOriginAction` 和双手入口。地面上的木料、手中物、容器和加工中的物料应有唯一归属。试验损坏、迁移和读写保护时，只使用脚本创建的临时世界。
4. 检查 `git diff --cached`。UE 可能在 `Config/DefaultEngine.ini` 里自动追加带令牌的 Android 调试配置，提交前请排除该段。测试文件、个人模板和日志不可混入。
5. 提交代码时请确认有权按 [MPL 2.0](LICENSE) 授权，并标明外部素材的出处、许可和范围。不要提交 Unreal Engine 引擎源码、运行库或第三方游戏文件。

可通过 `.\Tools\Context.ps1 -Symbols 'SaveWorld|UpdateRegions'` 快速定位代码。`.\Tools\Context.ps1` 会打印[公开开发日志](开发日志.md)。

## English

Forks and focused pull requests are welcome. The original author is on a break, so review may take time. Good first contributions include reproducing a workshop usability problem or testing two kilns sharing a cart with one free slot. Build and test instructions are in the [README](README.md). Include steps to reproduce, what you tested, and any save-format changes. Remove local paths, private logs and credentials before posting.
