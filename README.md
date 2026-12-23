# rouge

## 共同创作入口 · 技能设计框架

其他流派设计者从这里开始

- [技能设计与 UE 接入手册](docs/共同创作-技能设计与接入手册.md)
- [技能与成长规则 v1.2](docs/M5.5-技能与成长规则-v1.2.md)
- [回炉者完整设计示例](docs/M5.5-示范流派-回炉者.md)
- [各流派独立技能配置](Config/Skills/)

场景与场景特效可在独立分支制作。流派配置由各自目录维护，公共表由集成者合并导入。

《余烬回路：大楼攻坚肉鸽原型》（暂定名）UE 5.6 项目框架。

当前包含一楼试玩关卡、枪刀战斗、商店重生和回炉者样板。其他流派及后续楼层仍在制作中。配置校验可使用 `python Tools/validate_config.py`。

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

## 本机 MCP 连接方法（已实测）

> **原连接方式已废弃**：`trae/agent-7HyNWc` 分支上的 `Tools/setup_ue_mcp.ps1`（依赖 `@jjpxdev/unreal-mcp` + `.unrealmcp.json` + Python Remote Execution）与 `Tools/ue_bridge.py` 已不可用，已在 main 分支改用社区方案 **ue-mcp** 接入。下文步骤为 2026-12-20 在本机 UE 5.6.1 上实测通过的做法。

**为什么走 ue-mcp**：Epic 官方的 Unreal MCP 插件（`ModelContextProtocol`）从 UE 5.8 起才随引擎发布，本机 5.6.1 引擎内**不存在**该插件；VibeUE 同样要求 UE 5.8+。本机唯一可行路线是社区包 `ue-mcp`（官方支持 UE 5.4–5.9，要求 Node 20+）。

### 前置条件

- UE **5.6.1** 装在 `E:\UE_5.6`（`Engine\Build\Build.version` 为 5.6.1）
- Node.js **20+**（本机实测 v22.23.4）、npm 可用
- C++ 工具链：VS 2022 + MSVC x64（本机 `E:\visual`，MSVC 14.43.34808）+ Windows SDK（10.0.22621.0）—— 桥接插件要**编译**，没有工具链走不了
- 首次 `init` 会把桥接插件铺进 `Plugins/UE_MCP_Bridge/` 并在 `Rouge.uproject` 启用 `PythonScriptPlugin`、`UE_MCP_Bridge`、`PCG`、`GameplayAbilities`

### 1. 写 `ue-mcp.yml`（工程根，已入库）

```yaml
ue-mcp:
  editor:
    path: E:/UE_5.6/Engine/Binaries/Win64/UnrealEditor.exe
    buildToolPath: E:/UE_5.6/Engine/Build/BatchFiles/Build.bat
```

`buildToolPath` 填 `Build.bat` 的路径，ue-mcp 会用它的位置反推出引擎根 `E:/UE_5.6`。**不写这行会报 `no_engine`**：本机引擎没走 Launcher 常规路径注册，ue-mcp 自己找不到。

### 2. 铺桥接插件

```bash
cd <仓库根>
npx -y ue-mcp@latest init "E:/workbudy/spaces/2026_12_20_20-36-00/rouge/Rouge.uproject" --json --yes --clients=
```

`init` 会：把 `UE_MCP_Bridge` 源码铺进 `Plugins/UE_MCP_Bridge/`；在 `Rouge.uproject` 启用 `UE_MCP_Bridge` 等必需插件；往 `.gitignore` 追加 `ue-mcp.local.yml`、`.ue-mcp/sources/`；补齐 `ue-mcp.yml` 的 `version` / `contentRoots`。

### 3. 编译（首次约 7 分钟）

```bash
npx -y ue-mcp@latest build "E:/workbudy/spaces/2026_12_20_20-36-00/rouge/Rouge.uproject"
```

首次必须编译，否则 `status` 会报 `bridge_never_compiled`。同理，`RougeConfigValidator.cpp` 的编译错误会连带导致整个 target 编译失败（该文件的 `TSet::Add` 返回值用法已修，见提交历史）。

### 4. 配 MCP 客户端（WorkBuddy）

在 `C:\Users\19106\.workbuddy\mcp.json` 的 `mcpServers` 里**新增** `ue-mcp` 键（互不影响其它服务）：

```json
"ue-mcp": {
  "command": "npx",
  "args": ["-y", "--min-release-age=0", "ue-mcp@latest", "E:/workbudy/spaces/2026_12_20_20-36-00/rouge/Rouge.uproject"]
}
```

Windows 路径**必须用正斜杠**。改完配置不会自动生效：到连接器管理页右上角的「自定义连接器」里对 `ue-mcp` 点**「信任」**启用。

### 5. 自检

```bash
cd <仓库根>
npx -y ue-mcp@latest status --json
```

应看到：

- `engine.resolved: true`，`engine.root: "E:/UE_5.6"`，`engine.source: "editor.buildToolPath"`
- `plugin.deployed: true`、`plugin.compiled: true`、`plugin.enabledInUproject: true`
- `ok: true`、`problems: []`

再打开编辑器，让 AI 客户端调 `project(action="get_status")`，`editorConnected: true` 即全链路打通。

### 关于 `Plugins/UE_MCP_Bridge/`

桥接插件源码约 **17 MB / 670+ 个文件**（`Source/` 占绝大部分），**不入库**，已写进 `.gitignore`。克隆仓库后跑一次第 2 步 `npx -y ue-mcp@latest init …` 即可重建，脚本会重新铺源码并改回 `Rouge.uproject` 的插件开关。编译产物（`Binaries/`、`Intermediate/`、`Saved/`）同样不入库。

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
