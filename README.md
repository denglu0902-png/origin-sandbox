# 起源 · Origin

**一款从砍下第一根原木开始的生存建造原型。** 你可以沿着原木选位置切一块板，把余料用在下一个零件上。两块木件能不能拼起来，取决于你选的接合面。想烧砖，就挖黏土、垒窑、压坯，再把冷却的砖装上手推车。

Windows x64 · Unreal Engine 5.7 · C++ · 简体中文 · 键鼠 · 0.28.0

> **原作者暂时暂停开发，欢迎接手。** 你可以提交试玩反馈、修复一处问题，或 Fork 后独立维护。第一次参与可从 [接手任务与源码地图](CONTRIBUTING.md) 选一项。想了解现有进度请看 [公开开发日志](开发日志.md)。

![在林地里选择手推车操作，旁边有制坯台和散落的木料](docs/SimpleActions.png)

| 从同一根原木继续取料 | 两台制坯台和两座窑共用一箱原料 |
| --- | --- |
| ![在毛坯里定位板材](docs/SimpleStock.png) | ![选择要送往的窑和燃料](docs/SimpleSend.png) |

## 第一次运行

这是可编译的工程源码。需要 Windows、[UE 5.7](https://www.unrealengine.com/download)、Visual Studio 2022 的 C++ 游戏开发工具（MSVC v143 和 Windows SDK）及 [PowerShell 7](https://github.com/PowerShell/PowerShell/releases)。本项目使用 UE 自带的 Python 插件，初次构建会从仓库内的 12 张贴图创建材质，无需另找资源。

1. 下载源码 ZIP 并完整解压，或运行 `git clone https://github.com/denglu0902-png/origin-sandbox.git`。建议放在本机较短、可写的路径下。
2. 如果 UE 安装在默认位置，双击根目录的 `Play.cmd` 即可编译并进入游戏。首次运行需要等待引擎编译和生成材质。
3. 如果 UE 安装在其他位置，打开 PowerShell 7，切到仓库根目录，运行下面的命令。按实际安装位置修改第一行，指向包含 `Engine` 子目录的文件夹。

```powershell
$env:UE_ROOT = 'D:\Epic Games\UE_5.7'
.\Play.cmd
```

只编译、不进游戏可运行 `.\Tools\FirstBuild.ps1`。详细日志在 `Saved/Logs/FirstBuild.log`。入口地图用引擎自带的 `/Engine/Maps/Entry`，场景由项目代码在运行时创建。编辑器打开后可以点“播放”。

### 想先体验完整工序

在项目根目录用 PowerShell 7 运行 `.\Tools\Package.ps1`。完成后打开 `Builds/Windows`，双击 **工坊练习场.cmd**。练习场自带材料和设备，退出即重置。正常游戏请运行同目录下的 `Origin.exe`。

1. 按 **L** 打开工坊。选择木箱供料、手推车收货。
2. 两张台各点一次“压一块坯”。等坯晾干，雨天可给晾板搭棚。
3. 选择目标窑和燃料，送窑点火。等两座窑冷却，各点一次“装车”。
4. 按 **Esc** 回场景。朝手推车按 **F** 查看货物，空手按 **E** 推车，按 **X** 停车。

另有承重、滚木、生产和运输练习场。普通世界中，工作桌、模具和土窑需要自己制作或搭建。

### 常用操作

| 操作 | 键鼠 |
| --- | --- |
| 走动、跳跃、查看状态 | WASD、空格、按住 Tab |
| 拾取、收纳、放下 | Q 左手，双手空着按 E 用右手，手上有物品按 E 收好，X 放下 |
| 使用、更多操作 | 短按 F、长按 F |
| 背包、木工、装配 | B 打开背包，C 进入木工，选成品木件后按 F 装配 |
| 建造、垒泥、工坊 | J、K、L |
| 返回、保存、设置、退出 | Esc 逐层返回，再按 Esc 打开暂停菜单 |

**先试试切第二块板。** 选择原木，在木工页填长宽厚，去木料上定位。按 Q 切至端面，拖动选区，Shift 慢移，滚轮微调。按 V 预览，选“取下并继续”。第一刀留下的空位应禁止重复取料。需要更复杂的形状时，可选基准面、画草图、拉伸并选面切除。

### 当前边界

- 支持分区世界、结构破坏、落地拾取、储物、推车和多工位生产。游戏以模拟玩法为目标，承重和电机计算仅供游戏使用。
- 背包的“工具”可以[导入电机示例并试转](docs/Motors.md)。现阶段支持二进制 STL 和 CSV 参数。给生存世界中的设备供电仍待实现。
- 保留双手姿态接口。OpenXR 默认关闭，未验证 VR 设备。低配实体机、长期存档与多人协作仍需更多验证。目前是单机原型。
- 在本机完整编辑器初始化时出现过两条 `LogAutomationTest: Error: Condition failed`。如遇构建失败，请优先检查日志中第一处错误、脚本退出状态和缺失的资源文件。

### 验证与存档

在仓库根目录运行。前两项可以只安装 Visual Studio C++ 和 PowerShell 7。

```powershell
.\Tests\check.ps1
.\Tests\Context.ps1

# 以下需要 UE。先生成 Win64 版本，再执行回放
.\Tools\Package.ps1
.\Tests\Smoke.ps1 -Simple
.\Tests\Smoke.ps1
.\Tests\WorldSmoke.ps1 -Workshop
```

测试会创建临时世界或使用预置场景，不能代替真实玩家试玩。打包版存档位于 `Builds/Windows/Origin/Saved/Worlds/Main`，源码运行时位于 `Saved/Worlds/Main`。退出游戏后备份整个 `Main`，包括 `Regions` 子目录。木工模板另存于对应的 `Saved/WoodTemplates`。请勿把私人存档提交到仓库。

## 许可

原创代码采用 [Mozilla Public License 2.0](LICENSE)。欢迎修改、商用及分发。分发改版时请向接收者提供受许可文件及其修改的源码。独立的新文件可以采用其他许可。原始贴图来自 Poly Haven，适用 CC0。引擎需单独获取，详见 [许可与素材清单](NOTICE.md)。

## English

Origin is a single-player survival and crafting prototype for Windows, built with Unreal Engine 5.7 and C++. Cut reusable stock, mate wooden parts, build a kiln and move fired bricks between workstations. The interface is in Simplified Chinese. Development by the original author is on pause. Forks, playtest reports and pull requests are welcome.

With UE 5.7, Visual Studio 2022 C++ game tools, a Windows SDK and PowerShell 7 installed, run `Play.cmd` in the project root. For a custom engine path set `UE_ROOT` first. Run `Tests\check.ps1` for the standalone rule tests. See [contributing](CONTRIBUTING.md) and [licensing](NOTICE.md).
