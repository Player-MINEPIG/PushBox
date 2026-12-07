# 《六面机巧》协作约定

[English](AGENTS.en.md)

本文件适用于整个仓库。开始前查看当前分支和工作区改动。用中文说明改动、验证结果和待验收事项。

## 目录与提交范围

- `Docs/` 存放设计、制作流程和验收文档。玩法定义和术语以 [GDD](Docs/GDD.md) 为准。配置入口或操作流程有变化时，同步更新对应文档。
- `Demo/PushBox/PushBox.uproject` 是 UE 5.5.4 工程。工程内的 `Source/` 放 C++，`Content/` 放共享资产，`Config/` 放项目配置，`Design/` 放关卡数据和制作工具。
- 临时脚本、调试输出、本机工具和配置放在仓库根目录已忽略的 `.local/`。提交前检查暂存清单，只提交共享资源、文档、源码及构建所需配置。排除缓存、编译产物、个人存档、凭据和本机桥接插件。

## 分支与验收

1. 远端为 [Player-MINEPIG/PushBox](https://github.com/Player-MINEPIG/PushBox)。新功能从最新的 `origin/dev` 建独立分支。继续已有任务时先核对对应分支。保留其他未提交工作，必要时在 `.local/` 下建独立工作树。
2. 有意义的改动按意图提交并推送。向 `dev` 开 PR，说明改了什么、如何复验、实际结果和限制。修复失败的检查，通过后合入 `dev`，再核对合并提交。
3. 由项目负责人验收并决定何时从 `dev` 合入 `main`。未经明确指示，保留这一发布步骤给负责人。

## 通过虚幻盒子开发

用虚幻盒子连接目标工程。首次接入时在盒子中导入工程并安装匹配版本的 UnrealAgentLink。重启前保存编辑器中的改动。多个工程或工作树并存时，核对编辑器报告的完整路径和引擎版本，确保编辑的是本次任务的资产。

在仓库根目录用 PowerShell 检查连接。本机可使用下方入口，其他环境可替换为已安装的 `uebox` 命令。

```powershell
$project = (Resolve-Path 'Demo/PushBox/PushBox.uproject').Path
& '.\.local\uebox.cmd' doctor --project $project
& '.\.local\uebox.cmd' tools call ue_get_project_info --project $project
```

后续编辑器调用也要指定目标工程。用 UE 编辑器或其资产 API 编辑、保存并回读蓝图、关卡和数据资产。修改原生父类或反射字段后，先让编辑器加载新编译的类型，再保存依赖它们的蓝图。

## 实现与验证

- **兼容传统 UE 管线。** 资源应能在标准编辑器中打开、调整、保存和试玩。桥接插件保持编辑器可选，常规构建、打包和游戏运行可独立完成。
- **便于扩展。** 将棋盘规则、输入和表现分开。新增关卡优先复用已有规则和数据格式。变更字段时考虑旧关卡、存档和自动化工具的读取与迁移。
- **便于策划和 Agent 编辑。** 将常调参数放在详情面板、蓝图、数据资产或已有编辑工具中，给出清楚的名称、默认值和约束。人工修改与批量操作共用数据和校验规则。生成内容要同步维护生成源，并验证重新生成后能保留修改。
- **按改动选验证方式。** 在含玩法的分支上，调整战役前阅读 `Docs/困难关设计与验收.md` 和 `Docs/关卡实现与扩展.md`，同步相关回放并试玩关键决策。改界面参考 `Docs/UMG界面编辑.md`，在 UMG 和实际运行画面中核对布局、交互与可编辑性。按需运行相关的 `PushBox.Game` 自动化测试。交付时写明策划从哪里修改、Agent 如何复验。
- **核对编译。** [GitHub Actions](.github/workflows/build.yml) 在独立目录构建 `PushBoxEditor Win64 Development`。若任务排队，先检查带 `ue-5.5.4` 标签的 Windows 运行器是否在线。启动方法见下方 Windows 构建。分别报告编译、自动化测试和实际试玩的结果。

## Windows 构建

在 Windows 上安装 Unreal Engine 5.5.4，以及 Visual Studio 2022 的 C++ 游戏开发工具和 Windows SDK。将 `UE_ROOT` 指向引擎安装根目录。在仓库根目录运行以下 PowerShell 命令。

```powershell
$project = (Resolve-Path 'Demo/PushBox/PushBox.uproject').Path
& "$env:UE_ROOT\Engine\Build\BatchFiles\Build.bat" PushBoxEditor Win64 Development "-Project=$project" -WaitMutex
```

GitHub Actions 在本仓库面向 `dev` 或 `main` 的 PR，以及这两个分支收到推送时，执行同一编辑器目标的编译。运行器需要 `ue-5.5.4` 标签及 `UE_ROOT` 环境变量。本机运行器文件位于 `.local/actions-runner/`，运行器在线时可以接收任务。外部 fork 的 PR 需先由维护者审阅，再把可信改动纳入仓库分支进行编译。

本机以当前用户身份运行编译器。重启或注销后，可从仓库根目录运行 `& '.\.local\actions-runner\run.cmd'` 恢复接收任务。
