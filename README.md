# 六面机巧

[English](README.en.md)

《六面机巧》是一款以组件和地块为核心机制的科幻风推箱子游戏，玩家给箱子的六个面安装不同组件，利用不同地块的效果跨越阻碍，抵达终点。

[观看中英双语宣传片](Art/Trailer/SixFaces.mp4) · 33 秒

## 文档导航

| 想了解什么 | 文档 |
| --- | --- |
| 游戏目标、核心循环、玩家体验、组件和地块规则 | [游戏设计文档（GDD）](Docs/GDD.md) |
| 制作关卡、编辑官方战役、验证通关、修改攻略、读写 JSON | [关卡实现与扩展](Docs/关卡实现与扩展.md) |
| 如何设计和验收困难关 | [困难关设计与验收](Docs/困难关设计与验收.md) |
| 各关考点和示例解法（含剧透） | [配对战役考点复核](Docs/配对战役考点复核.md) |
| 修改标题页、按钮、地图和攻略界面 | [UMG 界面编辑](Docs/UMG界面编辑.md) |
| 配置开发环境、编译、测试和协作 | [项目协作约定](AGENTS.md) |
| 宣传片素材、渲染和复验 | [阶段宣传片](Art/Trailer/README.md) |

## Windows 试玩版

从 [GitHub Releases](https://github.com/Player-MINEPIG/PushBox/releases/latest) 下载 Windows ZIP，完整解压后运行 `PushBox.exe`。

发布前在 UE 的 Project Settings → Description → Project Version 填写新的三段版本号（例如 `0.1.0`），随代码提交到 `dev`。负责人将 PR 合入 `main` 后，Actions 使用本机 Windows 运行器和 GitHub CLI 打包 Win64 Shipping，按合并提交创建对应标签（例如 `v0.1.0`）和 Release。直接推送、创建标签或关闭未合并的 PR 都不会发布。已有版本不会被覆盖。

自动发布使用[双语下载说明](Docs/ReleaseNotes.md)。发布负责人可在 GitHub Release 中补充该版本的中英文改动说明。

复验时核对 Release 标签与合并提交，下载并解压 ZIP，检查标题页、进入战役和重启后的进度。若发布失败，先查看 Actions 日志与 Releases 草稿，确认没有重复版本后再重跑。

## 项目导航

用 UE 5.5.4 打开 [PushBox.uproject](Demo/PushBox/PushBox.uproject)，在 [Title 地图](Demo/PushBox/Content/PushBox/Maps/Title.umap) 中点击运行，即可进入游戏或关卡编辑器。工程名沿用 `PushBox`。

| 要找的内容 | 项目位置 |
| --- | --- |
| 官方关卡顺序、普通和困难布局、制作工具 | [Design](Demo/PushBox/Design/) · [官方战役清单](Demo/PushBox/Design/OfficialCampaign.json) · [原始布局](Demo/PushBox/Design/Boards/) |
| 地图、地块、组件和界面蓝图 | [Content/PushBox](Demo/PushBox/Content/PushBox/) |
| 玩家操作、组件行为和地块规则 | [Player](Demo/PushBox/Source/PushBox/Player/) · [Equipment](Demo/PushBox/Source/PushBox/Equipment/) · [World](Demo/PushBox/Source/PushBox/World/) |
| 关卡读写、战役进度和组件库 | [Boards](Demo/PushBox/Source/PushBox/Boards/) · [Campaign](Demo/PushBox/Source/PushBox/Campaign/) |
| 界面交互和关卡编辑器 | [UI](Demo/PushBox/Source/PushBox/UI/) |
| 自动化测试 | [Tests](Demo/PushBox/Source/PushBox/Tests/) |
| 引擎和打包配置 | [Config](Demo/PushBox/Config/) |
| 美术和音频源文件 | [Art](Art/PushBox/) |

## 版权与许可

Copyright © 2026 Zhu Bohan. All Rights Reserved.

欢迎个人学习、研究和本地修改，也欢迎制作实况、攻略和评测并获得平台收益。未经作者授权，禁止再发行、上架或商用本项目及其修改版本。完整条款见 [LICENSE](LICENSE) 和[英文译本](LICENSE.en.md)。
