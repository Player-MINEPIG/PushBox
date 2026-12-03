# 战役地块数据

官方棋盘是游戏直接读取的 JSON。请保留在项目的 `Design/Boards` 下，构建规则会自动打包。放进 `Content` 会触发 UE 数据表导入提示，遇到该提示直接取消即可。本机自制关卡另存于 `Saved/Boards`。

当前入口是 `/Game/PushBox/Campaign/PairedCampaign`，共 25 对。普通第 1 关沿用原地图，其余地图位于 `/Game/PushBox/Maps/Paired`。旧百关地图仍在项目中。

运行 `paired_course.py` 生成 Course.json，运行 `check_course.py` 检查考点。在 UE Python 命令行运行 `bake_course.py` 保存地图，末尾自动调用 `export_boards.py`。也可以单独运行导出脚本。导出器逐图核对关卡 ID、难度、格位、地表、起终点与转座，并回读全部文件。

文件位于 `Design/Boards/<FloorId>[_Hard].json`。版本 1 足以表示全部 50 张地图。坐标等于世界 XY 除以 100，surface 为完整资产对象路径。start、exit、socket、roll 分别表示起点、终点、转座和滚压触点。sealGyro 为楼层封印开关。hint 仅在主动查看攻略时显示。

modules 按库存顺序给出选关直达时的完整组件列表。type 使用 UE 类路径，face 为 -1 表示尚未安装。推进器从第 1 关可用，翻滚器、回转盘、跨隙足、磁引器分别从第 4、7、17、20 关可用。连续乘梯时由战役系统继承装配。通关记录和全解锁开关属于玩家进度。

新增地表 Anchor、Reverse、Glide、Brake 由地表资产记录特性。Reverse 自带顺时针转座。磁引器使用 /Script/PushBox.PBMagnet。棋盘格式保持版本 1。旧存档按楼层编号沿用，前四层保留历史文件名以兼容已有记录。

## 滚压换相

当 surface 为 Toggle 且 roll 为 true 时，显示 R+。只有翻滚落在这格才换相，平移、滑过和普通停靠均保留门色。旧自制图如果在换相台上叠加过 R 标记，也会采用此规则。移除 R 可恢复普通停靠换相。单独的 R 触点仍用于可选巡检。

只重建指定楼层时，可在启动 UE Python 命令行前设置环境变量 PB_BAKE_FLOORS，例如 `12 13 15 16`。适用于已有完整战役的项目，仍会逐张核对和导出全部棋盘。

只修改已有困难地图时，可同时设置 `PB_BAKE_HARD_ONLY=1` 和 `PB_BAKE_FLOORS`。该模式保留普通地图和战役目录，适用于标题、奖励和地图引用保持不变的调整。
