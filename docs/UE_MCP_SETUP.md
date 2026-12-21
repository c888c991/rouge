# UE-MCP 接入指南（换设备 / 新机器）

本文件是让 AI 客户端（WorkBuddy 等）连接 UE 编辑器的完整步骤，供**在另一台设备上从零接入**使用。步骤于 2026-12-20 在 UE 5.6.1 + Node 22 上实测通过，并附踩坑记录。

## 一、工具是什么、在哪

- 用的是社区开源包 **ue-mcp**（npm 包名 `ue-mcp`，MIT 协议，作者 `db-lyon/ue-mcp`），不是 Epic 官方的 Unreal MCP 插件。
- **为什么用它**：Epic 官方 MCP 插件要 UE 5.8 起才随引擎发布，本机是 UE 5.6.1，引擎里没有该插件；VibeUE 同样要求 UE 5.8+。社区 ue-mcp 官方支持 UE 5.4–5.9。
- **在哪**：npm 源 `npx ue-mcp@latest`，联网自动下载，无需拷贝。实测版本 1.4.16。
- 排障命令：`npx ue-mcp doctor`；官方文档 https://ue-mcp.com/docs/troubleshooting

## 二、前置条件

| 项目 | 要求 |
| --- | --- |
| 引擎 | UE 5.4–5.9（本项目用 5.6.1，`Rouge.uproject` 里 `EngineAssociation` 为 `5.6`） |
| 运行时 | Node.js 20+ |
| C++ 工具链 | VS2022 + MSVC x64 + Windows SDK（桥接插件要编译，没有走不了） |

## 三、两个配置文件各管什么

| 文件 | 管什么 | 位置 |
| --- | --- | --- |
| `ue-mcp.yml` | **引擎**路径（编辑器 exe + 编译脚本） | 工程根 `rouge/ue-mcp.yml`（已入库） |
| `mcp.json` | **项目**路径（AI 客户端连哪个工程） | `C:\Users\<用户名>\.workbuddy\mcp.json` |

## 四、接入步骤（另一台设备从零开始）

```bash
# 1. 克隆仓库（路径换成那台设备的实际目录）
cd <你放仓库的目录>
git clone https://github.com/c888c991/rouge.git

# 2. 改引擎路径：编辑 rouge/ue-mcp.yml，把 E:/UE_5.6 换成那台设备的引擎根
#    buildToolPath 指向 Build.bat，这行不能省（见踩坑 #1）

# 3. 铺桥接插件（项目路径换成那台设备的实际路径）
npx -y ue-mcp@latest init "<实际路径>/rouge/Rouge.uproject" --json --yes --clients=

# 4. 编译桥接插件（首次约 7 分钟）
npx -y ue-mcp@latest build "<实际路径>/rouge/Rouge.uproject"

# 5. 自检
npx -y ue-mcp@latest status --json
```

`ue-mcp.yml` 参考内容（引擎路径按实际改）：

```yaml
ue-mcp:
  editor:
    path: E:/UE_5.6/Engine/Binaries/Win64/UnrealEditor.exe
    buildToolPath: E:/UE_5.6/Engine/Build/BatchFiles/Build.bat
  version: 1
  contentRoots:
    - /Game/
```

自检应看到：`engine.resolved: true`、`plugin.deployed: true`、`plugin.compiled: true`、`problems: []`。

## 五、配置 AI 客户端（WorkBuddy）

在那台设备的 `C:\Users\<用户名>\.workbuddy\mcp.json` 的 `mcpServers` 里新增 `ue-mcp` 键（互不影响其它服务）：

```json
"ue-mcp": {
  "command": "npx",
  "args": ["-y", "--min-release-age=0", "ue-mcp@latest", "<实际路径>/rouge/Rouge.uproject"]
}
```

要点：

- **项目路径必须写 `rouge/Rouge.uproject`**，不要写别的测试工程。
- Windows 路径**一律用正斜杠** `/`。
- 想稳定复现可把 `latest` 固定为 `1.4.16`。
- 改完不会自动生效：到连接器管理页右上角「自定义连接器」里对 `ue-mcp` 点**「信任」**启用。

打开编辑器后，让 AI 客户端跑 `project(action="get_status")`，`editorConnected: true` 即全链路打通。

## 六、踩坑记录

| 编号 | 坑 | 现象 | 解决办法 |
| --- | --- | --- | --- |
| 1 | `no_engine` | ue-mcp 找不到引擎 | `ue-mcp.yml` 必须写 `buildToolPath` 指向 `Build.bat`（本机引擎没走 Launcher 注册） |
| 2 | `bridge_never_compiled` | 桥接插件没编译 | 首次必须跑 `npx ue-mcp build` |
| 3 | 缺 C++ 工具链 | 插件编译失败 | 装 VS2022 + MSVC + Windows SDK |
| 4 | 路径写反斜杠 | 配置失效 | Windows 路径一律正斜杠 |
| 5 | 改完 `mcp.json` 不生效 | 客户端连不上 | 到连接器页点「信任」 |
| 6 | 桥接插件不入库 | 克隆后连不上 | 17 MB / 670 个文件被 gitignore，克隆后重跑 `npx ue-mcp init` 重建 |
| 7 | 改 C++ 后重编译 | 报 `LNK1104`，DLL 被占用 | 先关编辑器再编译 |
| 8 | GitHub 推送失败 | 直连超时 / 证书错 | 走镜像 `gh-proxy.com`（本机 Steam++ 劫持导致） |
| 9 | `mcp.json` 指错工程 | 连到空测试工程 | 项目路径写 `rouge/Rouge.uproject`，别写 `ue-mcp-test/McpLinkTest.uproject` |

## 七、关于桥接插件 `Plugins/UE_MCP_Bridge/`

源码约 17 MB / 670+ 文件，**不入库**（已 gitignore）。克隆后重跑 `init` 即可重建；编译产物 `Binaries/`、`Intermediate/`、`Saved/` 同样不入库。
