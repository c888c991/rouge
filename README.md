# rouge

《余烬回路：大楼攻坚肉鸽原型》（暂定名）UE 5.6 项目框架。

当前仓库处于**框架 / 占位数据阶段**：没有美术资产、没有蓝图和关卡，只有配置数据与配置校验。所有数值都是占位值，规则约束（六选一、成长权重、满库三态、5 层 3 波、层末商店、楼顶撤离）已写进校验，改数后跑一次校验即可确认没破坏规则。

## 目录

| 路径 | 内容 |
| --- | --- |
| `Config/Data/*.csv` | 8 张配置表的占位数据，可直接作为 UE DataTable 导入源 |
| `Source/Rouge/Public/RougeTypes.h` | 枚举与 `FTableRowBase` 行结构体，列名与 CSV 表头一一对应 |
| `Source/Rouge/Public/RougeConfigValidator.h` | 配置强制校验（蓝图可调用） |
| `Tools/validate_config.py` | 同一套规则的离线校验，提交前跑 |
| `Rouge.uproject`、`Source/*.Target.cs`、`Source/Rouge/Rouge.Build.cs` | 最小 C++ 模块骨架 |

## 快速开始

1. **接入项目**：全新工程直接双击 `Rouge.uproject` 编译；已有工程把 `Source/Rouge`、`Config/Data` 拷入并把模块名加入 `.uproject`（本骨架模块名为 `Rouge`，改名需同步 `Rouge.Build.cs`、两个 `*.Target.cs` 和 `IMPLEMENT_PRIMARY_GAME_MODULE`）。
2. **编译**：VS 打开 `Rouge.sln`（首次需右键 `.uproject` 生成）→ Development Editor → 编译。
3. **导入配置表**：Content Browser 新建 DataTable → 选择对应行结构体 → 导入对应 CSV。对应关系见 [docs/config-schema.md](docs/config-schema.md)。
4. **校验**：编辑器跑 `URougeConfigValidator::ValidateAll`（蓝图节点），或命令行 `python3 Tools/validate_config.py`。

## 设计约束（已固化在校验里）

- 非通用流派恰好 6 个，每个流派恰好 1 个启动技能，启动技能不进普通解锁池、不带致命风险线。
- 普通层固定 3 波，Boss 层 1 波，共 5 层；每层必须能进商店，Boss 层必须同时有撤离前商店和楼顶撤离点。
- 基础权重 主导 50 / 通用 25 / 其他 25，主导归一化封顶 70%；每 3 次升级保底 1 个主导流派技能，每次升级免费刷新 1 次。
- 满库三态：剩余空格 ≥3 用 65/35/0，1—2 格用 45/55/0，0 格用 0/75/25 且至少 1 个升级选项。
- 技能库默认上限 8、主动 3；全局硬上限 11 / 4，商店扩展也不得突破。

## 占位与待定

- 六个非通用流派**名称与技能库内容未定**，表中为 `ARCH_01`—`ARCH_06` 与占位技能名，仅满足结构与校验。
- 美术风格未定，暂按末日废土方向，场景/主题字段只是字符串占位。
- `F05` 波数按 1 处理（Boss 单波），与策划案“每层 3 波”的表述存在口径差异，已在 `DT_Floor.csv` 显式标注为 Boss 层例外，需策划确认。
- 风险曲线只有 1 条占位线（`RISK_03`），阈值与缓解品为占位值。
