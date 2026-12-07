# 《六面机巧》阶段宣传片

[English](README.en.md)

[播放中英双语成片](SixFaces.mp4)（33 秒，1080p，30 fps，无旁白）。

前 12 秒使用项目的 Refit、JellyStop 录屏和标注为玩法示意的信标动画。随后依次展示 5 种组件、18 种地块、60 个关卡布局。地块按 Content/PushBox/Surfaces 的独立资产计数，含起终点及三个编号地块，转座和滚压触点不另计。战役按 Design/Boards 的普通和困难布局分别计数，各 30 个。片尾许可措辞依据仓库 LICENSE。

## 修改与复验

在 render.py 的 render、route 中改双语文案、时间和构图，在 main 中调整原声与音效。stills 保存项目界面和棋盘裁图、组件图标及下载二维码。更新发布状态时同步核实片尾和二维码。其余素材来自 Art/PushBox。

Windows 需要 Python 3、Pillow、微软雅黑及带 libx264 的 FFmpeg。在仓库根目录运行以下命令。预览图写入 .local/trailer/preview.jpg，完整渲染会覆盖成片。

    python Art/Trailer/render.py --preview
    python Art/Trailer/render.py
    ffmpeg -v error -xerror -i Art/Trailer/SixFaces.mp4 -f null -
    ffmpeg -ss 28 -i Art/Trailer/SixFaces.mp4 -vf quirc,metadata=print -frames:v 1 -f null -

最后一步需要带 quirc 的 FFmpeg。核对解码地址为 [GitHub 最新下载页](https://github.com/Player-MINEPIG/PushBox/releases/latest)，并在手机上检查字幕、节奏和扫码体验。
