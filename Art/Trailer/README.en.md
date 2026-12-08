# Six Faces Development Trailer

[简体中文](README.md)

[Watch the bilingual trailer](SixFaces.mp4) (33 seconds, 1080p, 30 fps, no narration).

The first 12 seconds use the project's Refit and JellyStop captures and a beacon animation labeled as a gameplay illustration. The trailer then shows five modules, 18 tile types, and 60 level layouts. Tile types are counted by distinct assets in `Content/PushBox/Surfaces`, including the start, exit, and three numbered tiles. Turn sockets and roll contacts are tile modifiers. The campaign count includes 30 Normal and 30 Hard layouts under `Design/Boards`. The end card follows the wording of the repository [license](../../LICENSE.en.md).

## Editing and Verification

Edit the bilingual copy, timing, and composition in `render` and `route` in [render.py](render.py), and the music and effects in `main`. `stills` contains UI and board crops, module icons, and the download QR code. When the release status changes, check the end card and QR code. The rest of the source material is in [Art/PushBox](../PushBox/).

On Windows, install Python 3, Pillow, Microsoft YaHei, and FFmpeg with libx264. Run the commands below from the repository root. The preview goes to `.local/trailer/preview.jpg`. A full render overwrites the trailer.

```powershell
python Art/Trailer/render.py --preview
python Art/Trailer/render.py
ffmpeg -v error -xerror -i Art/Trailer/SixFaces.mp4 -f null -
ffmpeg -ss 28 -i Art/Trailer/SixFaces.mp4 -vf quirc,metadata=print -frames:v 1 -f null -
```

The last command requires FFmpeg with quirc. Confirm that it decodes to the [latest GitHub release](https://github.com/Player-MINEPIG/PushBox/releases/latest). Check subtitles, pacing, and QR scanning on a phone.
