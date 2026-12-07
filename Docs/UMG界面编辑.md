# 在 UMG 中修改游戏界面

[English](UMGEditing.en.md)

用 UE 5.5.4 打开工程，在内容浏览器进入 `/Game/PushBox/Interface`。首次拉取含 C++ 改动的版本，先关闭旧编辑器并重新编译 PushBoxEditor，再打开控件蓝图。不要用尚未加载新父类的编辑器保存蓝图。

界面说明沿用[游戏设计文档](GDD.md)的组件与地块名称。编辑器中的资源名和控件名保持原样。

## 从哪里改

| 控件蓝图 | Designer 中可调整的内容 |
| --- | --- |
| WBP_Flight | 菜单、关卡名、罗盘、四个方向栏、改装入口、旋转视角按钮 |
| WBP_Refit | 标题、小地图、完成按钮、选面说明 |
| WBP_Title | 主标题「六面机巧」在 `Slot_Heading` 下的 `Text_Heading` 中修改。三个主按钮也在此蓝图中。 |
| WBP_Menu | 暂停菜单的常用操作 |
| WBP_Guide | 攻略标题 |
| WBP_Archive | 图鉴分类和收卷按钮 |
| WBP_Floors | 返回和独立关卡入口 |
| WBP_Library | 返回和新建入口 |
| WBP_TextEntry | 关卡名称和提示的输入框 Entry、操作说明 |
| WBP_Editor | 返回、提示、新建、打开、撤销、重做、保存、试玩 |

静态控件在 Designer 中改。动态棋盘绘制和拾取查 `Source/PushBox/UI/PBBoardScreen.cpp`，攻略查同目录的 `PBGuide.cpp`。改完同时检查 Designer 和运行画面，尤其要在缩放后点击控件边缘。

## 移动小地图

1. 打开 WBP_Refit，切到 Designer，在层级中选中 Slot_Map。
2. 在 Canvas Panel Slot 中改位置和尺寸。默认左上角坐标为 (18, 62)，尺寸为 174 × 142。给左侧装配列表留出空间。
3. 在类默认值的 Palette 中调整 Player Color 和 Exit Color。地块颜色来自各自的 Surface 数据资产。
4. 编译并保存。在起点进入改装，检查缩略图、点击放大、再次点击或按 Esc 收起。选中安装面后也应能查看地图，不会提交装配。

地图固定上北下南、左西右东。飞行罗盘会随镜头转动。默认视角左上为北，右上为东。世界坐标 −Y 是北，+X 是东。修改攻略时也使用这套方位。

## 分页攻略

按 Esc 打开暂停菜单，点击攻略。左图按世界方位标出本阶段需要安装的组件和翻滚箭头。图示固定在本次装配时的朝向，翻滚或回转后无需照图复原。右侧按移动方向描述推进、翻滚、回转、跨越和磁引，标明落点，时间按 0.5× 速率换算，从上一次动作触发开始计时。用按钮或滚轮翻页，同一关重新打开时保留页码。本机已发布关卡使用相同的装配图和分页方式，作者提示附在末尾。没有录制的关卡只显示作者提示。

本机发布确认、验证状态和步骤编辑使用动态控件。按钮与弹窗布局在 `PBBoardScreen.cpp`，录制和结果提示在 `PBHUD.cpp`，步骤文字输入复用 WBP_TextEntry。改布局后从 Title 运行 `PushBox.Game.Publish`。

策划修改独立关卡的附加提示时点「提示」。修改生成的步骤时点「编辑攻略」，操作见[发布与通关验证](关卡实现与扩展.md#发布与通关验证)。在 PIE 中可将带攻略的草稿[写入官方关卡](关卡实现与扩展.md#在-ue-中直接修改官方关卡)。官方列表由 `PBOfficialScreen.cpp` 绘制，输入关号复用 WBP_TextEntry。

### 维护者如何更新原始战役攻略

未被 PIE 修改的原始战役攻略由 `Design/course_guides.py` 读取 `Course.json` 的普通和困难回放生成。平面关根据移动、翻滚和转座推算各次装配，立体关的观察提示在 `AIR` 中按触发顺序维护。若改了布局或回放，先按[战役制作流程](关卡实现与扩展.md)重新生成全部数据。只改攻略文案时，在工程目录执行 `python Design/export_boards.py` 同步棋盘与 `Design/Guides.json`，再执行 `python Design/check_course.py` 核对，再运行 `python Design/review_course.py` 同步中英文逐关示例。不要直接修改生成文件。攻略图的六面顺序为东、南、西、北、顶、底，与[关卡 JSON](关卡实现与扩展.md#关卡-json)的安装面编号不同，空字符串表示无需安装，内部编号用于查找组件图标和名称，后可附翻滚方向。攻略不显示设备按键。

`PBGuide.cpp` 控制两栏、翻页和每页行数。每次改装另起一页，续页重复本阶段装配图，连按动作尽量放在一起。用 Game 地图参数 `?PBIndex=12` 检查普通 13 的多次改装与续页，用 `?PBIndex=28?PBHard=1` 检查困难 29 的空中操作。运行 `PushBox.Game.Guide`，加 `-CampaignPreview` 可逐页截图。

## 更换背景

在 Designer 里选外层 Slot_ 面板。展开 Appearance → Brush → Image，选择贴图或材质域为 User Interface 的材质。要保留图片边角，可把 Draw As 设为 Box 并设置 Margin。清空 Image 即可恢复原来的斜切渐变面板。Frame 下的 Angled 控制斜边，还可调整 Edge、Face、Recess 和高亮。方向栏和图鉴分类的边框颜色会随游戏状态变化。

运行时生成的面板使用各页 Class Defaults → Palette → Panel Brush。留空沿用斜切面板。图片自带颜色时，将画刷 Tint 保持白色。

## 布局和样式约定

- 按 1220 × 710 设计，项目按宽高较小的缩放比例适配。建议再用 16:9 和超宽窗口试玩。
- 保留根 Canvas Panel、Slot_ 控件和 Text_ 子控件的名称。Slot_ 保持为根节点的直接子项，使用单点锚点、固定尺寸、位置和对齐调整布局。点击范围读取这些参数。渲染变换、拉伸锚点和自动尺寸不会同步到手动命中区域。
- 普通按钮可直接修改子文本、字体、边框画刷和颜色。新增操作需要接入 C++ 输入逻辑。装饰控件可放在对应容器内。
- Text_Level 运行时显示实际关卡名。罗盘、方向栏和地图的示例文字会被实时内容替代。调整这些区域的位置和底图时选外层 Slot_。方向栏内部图标按原始 146 × 54 尺寸居中。
- 每页折叠的 BodyStyle 提供动态文字的基础字体和字号。类默认值中的 Panel Fill 控制动态面板底色。
- 地图格子、投影连线、装备选择、列表行、部分条件按钮与弹窗由 C++ 按游戏数据组织。动态内容使用复用的 UMG Image 和 TextBlock。输入弹窗使用 UMG Editable Text Box，请保留 Entry 名称。Designer 只显示静态部分，完整效果请在游戏中查看。


## 通关弹窗

弹窗沿用 WBP_Flight 的动态面板和文字样式。按钮位置和文案在 APBHUD::Flight，灰色选项不注册点击区域。用 Game 地图运行 PushBox.Game.Intro 可复验普通通关和下一关。PushBox.Game.Finish 检查坠落出屏、跨难度乘梯、锁定按钮和返回普通关。加上 -CampaignPreview 可保存运行截图。
