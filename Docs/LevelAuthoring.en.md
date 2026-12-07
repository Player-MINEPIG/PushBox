# Level Authoring and Extension

[简体中文](关卡实现与扩展.md)

See the [Game Design Document](GDD.en.md) for rules and terminology. Paths on this page are relative to `Demo/PushBox` unless otherwise stated. The parenthetical Chinese labels match the game UI.

## Editing a Level

**You can create, verify, and publish a local level without code.** Open an official template from **Start Game → Standalone Levels** (`开始游戏 → 独立关卡`). Select Normal or Hard and edit a copy. Use **Playtest** (`试玩`) to check the result, then save with Ctrl+S. Local copies go in `Saved/Boards`, which keeps the campaign intact.

To update the official campaign, play Title in the UE editor and choose **Level Editor → Edit Official Levels** (`关卡编辑器 → 编辑官方关卡`). There you can write back a particular difficulty, insert a level, or reorder them. Regular saving and local publishing affect only the local copy.

- [In-Game Level Editor](#in-game-level-editor) covers painting, layers, and playtesting.
- [Publishing and Solution Verification](#publishing-and-solution-verification) covers recording, automatic verification, and guide editing.
- [Board JSON](#board-json) describes what the file stores and why.
- [Editing Official Levels in UE](#editing-official-levels-in-ue) covers inserting, reordering, and filling in the other difficulty.
- [Maintaining the Original Campaign and Regression Fixtures](#maintaining-the-original-campaign-and-regression-fixtures) covers generation and verification.

## In-Game Level Editor

Choose **Level Editor** (`关卡编辑器`) from the title screen. A new level comes with a start, normal tiles, an exit, and one Thruster, ready to playtest. Click the name at the top to rename it. Click **Hint** (`提示`) for an optional author hint and press Enter to confirm.

- Select tiles on the left. Drag with the left button to paint and use the right button to erase. Placing a new start or exit turns the previous one into a normal tile. Click to add a turn socket or roll contact to a tile, and click again to remove it.
- Use the arrow keys to pan and the wheel to zoom. Ctrl+Z undoes a whole stroke, Ctrl+Shift+Z redoes it, and Ctrl+S saves. Adjust each module count on the right. Set the Turntable count to zero if it is unnecessary. Turn sockets and roll contacts are under **Tile Modifiers** (`地块附加项`).

**Placing module pickups.** Click a module's name on the right and then an existing tile. A tile holds one pickup. Click with a different type to replace it, or click with the same type or right-click to remove just the module. Drag to paint pickups. The plus and minus buttons separately set the standalone starting count and the target for temporary campaign top-ups when skipping ahead.

For example, put a workshop between the start and exit. Select **Thruster** (`推进器`) and place it on the workshop. Set the initial count to one. Use the first Thruster to reach the workshop, stop, open Refit, and install the second Thruster you just picked up. Use it to reach the exit. A pickup on a normal tile also works. You still need to return to the start or a workshop to install it.

- You can save an unfinished board. Playtest checks start and exit, assets, coordinates, and mounting faces. Solution verification happens during publishing. Playtest uses the current draft. Choose **Back to Editor** (`返回编辑器`) to keep editing. Save before quitting.
- Choose **Start Game** (`开始游戏`) and then **Standalone Levels** (`独立关卡`) at the upper right of level select. Edit, play, or delete local levels there. Deleting shows the level name and permanently removes the file on confirmation. Press Esc or **Cancel** (`取消`) to back out. If a deleted file was open for editing, the in-memory draft survives. Play official templates directly or edit a local copy. Standalone play has separate progress from the campaign.

Local copies and standalone levels share the same JSON format. UE runtime uses `Demo/PushBox/Saved/Boards` from the repository root. Windows development packages use `PushBox/Saved/Boards` alongside the executable. The two directories are separate. Copy a file in and click **Local Levels** (`本机关卡`) again to refresh. Saving after renaming updates the existing file.

### Layer Editing and 3D Movement

The editor opens in top-down view on the current layer. Use the layer buttons or Page Up and Page Down to switch through layers 0–16. Press V or click the view button for an oblique view. Hold the middle mouse button over the board and drag horizontally to orbit or vertically to pitch, then release. Camera rotation leaves the board and undo history unchanged. The active grid overlays tiles on other layers. Active tiles have a bright edge and the hovered cell stays highlighted. Other layers show their numbers. Painting and erasing affect only the current layer. Keep the entire column above the exit clear for the elevator animation.

The speed button to the left of the archive cycles through 1×, 0.5×, and 2×. Movement, gravity, rolling, elevator travel, and cooldown share simulation time. UI response and music retain their normal speed. Speed persists between levels and resets to 1× on restarting the game.

Numbers on platform walls show the height of the platform top. Mount a Thruster on the bottom and press Space to jump. In the air, fire another Thruster sideways or use the Magnet at the anchor's height. Mount the Roller on the face against the wall and adjust the arrow with Q/E during refit. Rolling up gains extra height. A sideways roll without support below drops the cube. Wall rolls change the world orientation of other modules. The cube cannot roll if wedged on both sides. Before rolling, the game checks the actual roll path for wall collisions. It allows a roll that ends over empty space.

### Adding Tile and Module Types

Create a `UPBSurface` data asset in `/Game/PushBox/Surfaces`, or a concrete `UPBModule` Blueprint subclass in `/Game/PushBox/Modules`. Fill in the name and appearance, then restart the game session to refresh the asset list. Native module subclasses and assets referenced by the campaign also appear. Repackage a release to include added assets. The editor configures existing mechanisms. New mechanics require UE implementation, and new per-cell parameters also require format and editor changes.

## Publishing and Solution Verification

| Action | Result |
| --- | --- |
| Save (`保存`) | Saves the current version. It can lack a solution, start, or exit. |
| Playtest (`试玩`) | Checks the basic format and opens the current draft. Clearing has no effect on publish status. |
| Publish (`发布`) | Explains recording, then starts from the beginning on confirmation. A clear followed by a successful automatic replay saves it as a locally published level. |

### Publishing for the First Time

1. Click **Publish** (`发布`) at the lower right of the editor. Read the instructions and click **Start Playtest** (`开始试玩`). Save first if you want to keep an unfinished draft. Guide text is optional.
2. Refit, move, and clear the level as usual. You can rotate the camera, pause, or adjust speed. Restarting or falling during recording restores the entry loadout and starts a new recording. Returning to the editor early leaves the level unpublished.
3. On clear, the game replays from the initial state. It saves to local levels only when every action executes and the clear condition is met again at the recorded simulation time. Press Esc to cancel playback. Failure or cancellation preserves any previously saved file.
4. Return to the editor. Click **Edit Guide** (`编辑攻略`) to review or change each step. Use Enter to confirm text, then click **Done** (`完成`) and save. Each step can be 1–48 characters. Add visual cues such as “Thrust east once clear of the ledge.” The author text under **Hint** (`提示`) is appended to the guide.
5. Under **Standalone Levels → Local Levels** (`独立关卡 → 本机关卡`), open the level marked **Published** (`已发布`). Pause and choose **View Guide** (`查看攻略`) to see diagrams and steps. Publishing sets a local status. Authors can still play drafts. This version provides local files for play and has no upload, distribution, or permissions management.

### When to Clear the Level Again

- After changing the title, author hint, or guide text, save directly. Text edits leave recorded actions intact. **Reverify** (`复验`) replays those actions. Read the new text to judge its accuracy.
- Changing the layout, tile modifiers, modules, or Turntable restriction returns the current version to draft status. Saving replaces the local file. To publish the updated version, clear it again. Successful republishing replaces the old step text with the newly generated guide.
- After changing rules or shared assets, run **Reverify** manually. If it fails, inspect the current draft and record a new clear. The saved verification applies to the route at the time of saving.

### How Replay Works

Standalone recording captures the accepted inputs rather than using campaign examples. It records the module instance, mounting face, Roller arrow adjustments, and activation time. Time uses 120 simulation ticks per second, excluding time paused or spent refitting. Automatic replay uses the actual movement, collisions, cooldown, beacons, and exit checks. The guide uses world directions from the replay and measures intervals between consecutive actions in real seconds at 0.5× speed.

The optional `solution` in a local file contains the layout signature `layout`, the clear tick `finish`, the `inputs` sequence, and guide `stages`. The layout signature covers tiles, module order, initial mounting faces, and the Turntable restriction. Older files without recordings remain editable and playable. A mismatch is loaded as a draft. The signature detects layout changes and provides no tamper protection.

From Title, run `PushBox.Game.Publish` with rendering enabled to check cancel, restart, clear, edit, load, layout changes, failure routes, and vertical actions. Run `PushBox.Game.Boards` to check regular editing. [PBPublish.cpp](../Demo/PushBox/Source/PushBox/Player/PBPublish.cpp)

## Board JSON

Each board object stores a layout and playtest configuration for one difficulty. This two-layer example places the start at tier zero and the exit one cell east and one tier higher. The player mounts a Thruster on the bottom to jump and another on the west face to thrust east. Both come from inventory.

```json
{
  "version": 2,
  "title": "Jump and Thrust East",
  "hint": "Wait until the bottom of the cube clears the ledge, then thrust east.",
  "sealGyro": false,
  "tiles": [
    {"x": 0, "y": 0, "z": 0, "surface": "/Game/PushBox/Surfaces/LiftStart.LiftStart", "start": true},
    {"x": 1, "y": 0, "z": 1, "surface": "/Game/PushBox/Surfaces/LiftExit.LiftExit", "exit": true}
  ],
  "modules": [
    {"type": "/Script/PushBox.PBThruster", "face": -1},
    {"type": "/Script/PushBox.PBThruster", "face": -1}
  ]
}
```

This is the geometry of Normal level 26 with only the two modules needed for the solution. The official file keeps six. Compare it with the flat example. [Level 26 JSON](../Demo/PushBox/Design/Boards/26_Vertical.json) · [Level 1 JSON](../Demo/PushBox/Design/Boards/01_Ignition.json)

| Field | Format and rules | Rationale |
| --- | --- | --- |
| `version` | Integer, 1 or 2. The editor saves version 2. | Loads older flat boards that omit height. |
| `title`, `hint` | The title is a required string and must be nonempty for playtest. The hint is optional. | A standalone file can carry its hint. Paginated official guides also carry loadout diagrams and step timings. |
| `tiles` | Required array of up to 4,096 tiles. Write only occupied cells. | Gaps need no null entries. Tiles can share planar coordinates at different heights. |
| `x`, `y`, `z` | Integers. East is +X and south is +Y, both from −512 to 512. Up is +Z, from 0 to 16, with a default of 0. Each cell is 100 cm. `z` is the height of the platform top. | Flat and vertical levels share coordinates. Identical triples conflict. |
| `surface` | Required UE tile data asset path, for example `/Game/PushBox/Surfaces/Workshop.Workshop`. | Tiles share friction, presentation, and trigger rules. A shared asset change affects all levels referencing it. |
| `start`, `exit` | Booleans, default false. A playable board needs one start and one exit at separate locations. Keep the entire column above the exit empty. | Define spawn and clear positions and leave room for the elevator. Set the markers explicitly regardless of the chosen texture. |
| `socket`, `roll` | Booleans, default false. Add a turn socket and roll contact, respectively. | A base tile can use different modifiers. For example, a phase switch with `roll` only switches on roll entry. |
| `pickup` | Optional tile field with a module class path such as `"/Script/PushBox.PBThruster"`. Omit it for no pickup. | Independent of surface, socket, and contact. Tiles at different heights at the same planar coordinate can each hold a pickup. |
| `modules`, `type` | Required array of up to 128 modules, each with a required class path. Types may repeat. | Standalone inventory uses array order. Recording distinguishes copies by index. The campaign only tops up by type when skipping ahead with all levels unlocked. |
| `face` | Initial mounting face for standalone levels. Omit or set −1 for unmounted. 0–5 mean east, west, south, north, top, and bottom in the initial pose. No two mounted modules can share a face. | Indices name faces of the cube itself. Their world directions change when the cube rotates. |
| `sealGyro` | Optional boolean, default false. True disables the Turntable for this level. | Supports older levels with this restriction. The legacy `fixedKit` field is ignored. |

A local file can be up to 4 MiB. Drafts can omit start and exit. Loading checks structure, ranges, and duplicates. Playtest also checks assets, endpoints, clearance, and mounting conflicts. Solvability is checked separately. [PBBoardFile.cpp](../Demo/PushBox/Source/PushBox/Boards/PBBoardFile.cpp) · [PBBoards.cpp](../Demo/PushBox/Source/PushBox/Boards/PBBoards.cpp)

**Why JSON?** A shared scene can load different boards. Standalone boards and campaign layouts share reading, writing, and validation. Text is easy to exchange, compare, and check in batches. Referenced UE assets must exist. Verify references after renaming or removing assets. New tile types still require assets.

Guide diagrams use east, south, west, north, top, bottom. Recorded module indices follow initial inventory order and then actual pickup order. `solution.itemTypes` stores their types so players can see later loadout diagrams before collecting a module. Moving or replacing a pickup invalidates prior verification.

## Editing Official Levels in UE

Open Title in UE, choose Play In Editor (PIE), and select **Level Editor → Edit Official Levels** (`关卡编辑器 → 编辑官方关卡`). Write access is available only in PIE. Standalone play, packaged builds, and the player-facing official template list use read-only campaign data.

1. **Edit an existing layout.** Select Normal or Hard and click **Open** (`打开`) on the target row. Edit it on the canvas and playtest. Reopen the official list, click **Replace with Draft** (`用草稿覆盖`) on the same row, and confirm. The write validates the layout. For a replayable guide, publish locally first and then write the draft with the guide. A level without a guide shows its hint.
2. **Insert a level.** Make one layout on the canvas, choose its difficulty, and click **Insert Current Draft by Level Number** (`按关号插入当前草稿`). Enter a level number starting at 1 and press Enter. Inserting level 3 moves the original level 3 to 4 and shifts later levels up. The other difficulty shows **Pending** (`待补做`). When ready, click **Fill with Draft** (`用草稿补上`) on the same row. Level select skips missing variants.
3. **Reorder levels.** Drag the number at the left to a target row on the same page, or click **Move To** (`移至`) and enter the final level number to move across pages. On confirmation, both difficulties move together. Writes update project files immediately. Canvas undo applies only to the draft.
4. **Check actual inventory.** Return to Title and enter from campaign level select. Normal entry uses the player's module inventory. Skipping ahead with all levels unlocked temporarily fills any shortfall by module type. Extra owned modules stay available. Only pickups banked on a clear and clear rewards are added permanently. Standalone play always starts with the counts set on the right of the editor.

### Level Numbers and Files

The `floors` array in `Design/OfficialCampaign.json` is ordered by level number. An empty array uses the original `PairedCampaign` order. Every row retains its `id`. `normal` and `hard` may each store a board object in the format above. Original variants without overrides still load `Design/Boards/<id>[_Hard].json` and use the original guide. New levels get independent IDs and missing variants stay empty. Insertion requires no file renames. Existing progress and rewards stay attached to the original levels, and the original campaign's Python exporter leaves PIE edits intact. The manifest ships in the packaged game.

A pickup is identified by level ID, difficulty, 3D coordinate, and module type. The game awards it once after a clear. Moving it or changing its type makes it a new pickup. Existing exit rewards are still claimed once per level ID across both difficulties. To reward players in a new level, put a pickup on a tile.

## Maintaining the Original Campaign and Regression Fixtures

The original 30 pairs are in `Design/Boards`. Each cell is 100 cm across. Empty cells remain unsupported. The game spawns tiles and frames the board at runtime.

The campaign uses two UE maps. Title hosts the menus. Game is the shared scene and defaults to Normal 1 when played directly. Level selection and elevator travel pass the zero-based `PBIndex` and `PBHard`. Standalone playtest uses `PBLocal` and the in-memory draft. On elevator travel, the game loads the target board in the background, waits for the cube to exit the frame completely, swaps boards, then raises the cube into the new start from below.

Use this workflow for original campaign levels and the existing batch regression fixtures. Routine PIE editing can skip it. Verify layouts overridden by the manifest separately, since original example actions apply to the original boards.

1. Edit chapters 1–5 in `Design/paired_course.py` and chapter 6 in `Design/vertical_course.py`. Maintain layouts, design goals, and sample actions for both difficulties together. See the [paginated guide](UMGEditing.en.md#paginated-guide) for guide wording and midair cues. Update the [level-by-level design goals](HardLevelDesign.en.md#decisions-to-test-in-each-pair).
2. Run these commands in the UE project directory with Python 3.11. The first writes `Course.json`, boards, and `Guides.json`. The second compares exports and searches the first 25 pairs. The third updates the [Paired Campaign Review](PairedCampaignReview.en.md) in both languages. Review and commit the output together. Update the English wording in `Design/review_course_en.py` when adding level titles or changing walkthrough text.

   ```powershell
   python Design/paired_course.py
   python Design/check_course.py
   python Design/review_course.py
   ```

3. If chapters, titles, teaching tags, or rewards change, also run `Design/bake_course.py` in UE Python, save `PairedCampaign`, and read it back. When adding or removing levels, check stable IDs, initial rewards, level-select inventory, and old progress. Keep existing IDs. A display number alone is insufficient to infer the file name.
4. Replay both difficulties using the commands below. Also enter the edited levels directly from level select and check inventory and guides. Pay particular attention to landing heights and action timing in vertical levels.

In old campaign 3D replays, `m0D` mounts module 0 on the bottom and `r1EU` places Roller 1 on the east face with its arrow pointing up. `f0` activates module 0, `t96` waits 96 physics ticks, and `at1,0,1` checks the resting coordinate. A tick lasts 1/120 second. Replay indices are independent of the player's directional controls.

## Runtime State

| Owner | State | Entry points |
| --- | --- | --- |
| Cube `APBBox` | Continuous position, velocity, roll orientation, fixed timestep, elevator animation, and docking checks | The cube faces, radar, and direction slots share `Fire`. Modules request actions through `ApplyGridImpulse`, `RollOneCell`, and `Brake`. |
| Campaign inventory `UPBInventory` | Permanent modules, claimed rewards, current pickups, skip-ahead top-ups, and the entry snapshot | Entering a tile immediately awards its pickup for the current run. Restart restores entry state and a clear saves pickups. Old saves reconstruct rewards from cleared levels on first load. |
| Board and surface types `APBRoom / UPBSurface` | Which cells are supported, tile behavior, and start and exit references | Board coordinates and height are used to look up support, sidewalls, and mechanisms. |

The player can own several copies of a module type. The inventory appends them in claim order and each instance has a stable index. Swapping two fitted modules changes their mounting faces. A manual restart restores the starting assignment. On a fall, the game waits for the cube and all attachments to pass below the camera before resetting. It reuses the cube and inventory, clears old momentum, and drops the cube onto the start under gravity in `DropIn`. Elevator travel carries over orientation and mounting assignments from departure.

## Source Code and Presentation Assets

Under `Source/PushBox`, C++ is organized into `Boards`, `Player`, `Equipment`, `World`, `Campaign`, `UI`, `Rendering`, `Game`, and `Tests`. `Boards/PBBoardFile.cpp` handles board files. `UI/Archive` handles the unfolding scroll and model capture. UE type names and asset references are independent of those disk paths.

Direction slots and WASD share `APBBox::FaceForScreen`. W and S select the face currently pointing up and down. A and D select the two horizontal faces toward the camera and distinguish left and right by projection onto the camera's right axis. At the midpoint of a roll, all slots switch together to the new mounting orientation. The upper-left compass rotates with the camera. Dotted lines connect modules on hidden faces to clickable icons. Press Esc and choose **View Guide** (`查看攻略`) to see the level guide. For a new module, `UPBModule` supplies `Sprite`, `Feature`, `RimSlot`, `FaceMesh`, and `Description`. Mounted models use local Z=0 as the panel's top boundary. The rim material exposes `Color`.

`UI/PBHUDStyle.cpp` draws beveled panels and applies the same slope to hit testing. Text uses `FSlateFontInfo` with `UFont` to generate glyphs at the viewport font size and measure centering at the same size. `UI/Refit` holds the temporary local face and module selections. The picker draws its background about a fixed center and uses scroll position for drawing and hit testing rows. Selection changes preview the swapped loadout on the cube. Confirming commits to inventory through `Fit`. Cancel restores every cube face from actual inventory. `Player/PBBoxRefit` changes only the display shell, attachment, and camera transforms. Six-face unfolding, face highlights, and closing animations share model coordinates. The archive orders tiles by the campaign `SurfaceLibrary` and lists module types once in first-award order. Previews capture the real module model or a tile with the same `Surface`. Preview tiles are excluded from the level's grid index. The scroll rails and direction sprites are in `/Game/PushBox/Interface`.

In the board editor, add a normal turn socket modifier or select the counterclockwise socket tile. `APBTile::DisplaySocket` controls the arrow shape and color. The arrow and gameplay share `UPBSurface::TurnSign` for direction. When replacing `M_OrbitalToon`, enable **Used with Instanced Static Meshes** so the arrow uses the intended material.

## Regression Verification

Run `PushBox.Game.Height` with rendering enabled from `/Game/PushBox/Maps/Game?PBIndex=29?PBHard=1` to check game speed, cooldown, and magnetic anchors in offset columns. The Boards test covers layer editing, saving and loading, and exit clearance.

Run `PushBox.Game.Intro` with rendering enabled from the Game map's default start. After mounting the Thruster, pressing 1 should leave the cube in place. Pressing A and clicking the direction slot should each move it one cell. For vertical levels, also check that Space fires the bottom Thruster.

Run `PushBox.Game.Boards` with rendering enabled from Title. It checks drag painting, undo, redo, local save and load, playtest clears, returning to the draft, standalone entry, and loading official templates.

Run `PushBox.Game.Pickup` from Title with rendering enabled and `-Unattended`. Check painting pickups, Ctrl+Shift+Z, installing pickups mid-level, restarting, publish replay, and banked campaign rewards. Open Title in the UE editor with `-Unattended` to run `PushBox.Editor.Official`. The test enters PIE, inserts a first level using a temporary manifest, fills in its Hard layout, moves the pair, and reloads it.

`PushBox.Game.Campaign` and `PushBox.Game.HardCampaign` replay the full Normal and Hard campaigns, respectively. Start `PushBox.Game.Title` on Title and `PushBox.Game.Directory` on Game. Add `-CampaignPreview` to the latter for a `SocketArchive` screenshot to check arrow colors and overlays.

After building the editor target, run this command from the repository root in PowerShell. Set `UE_ROOT` to the UE 5.5 installation.

```powershell
$project = (Resolve-Path 'Demo/PushBox/PushBox.uproject').Path
& "$env:UE_ROOT/Engine/Binaries/Win64/UnrealEditor-Cmd.exe" $project /Game/PushBox/Maps/Game -game -NullRHI -Unattended -NoSound '-ExecCmds=Automation RunTests PushBox.Game.Campaign' '-TestExit=Automation Test Queue Empty'
```

Run this command from the UE project directory to verify the Hard campaign. For a single level, use the level number minus one as `PBIndex`, for example 6 for Hard 7. Full replays start at 0.

```powershell
& "$env:UE_ROOT/Engine/Binaries/Win64/UnrealEditor-Cmd.exe" "$PWD/PushBox.uproject" "/Game/PushBox/Maps/Game?PBIndex=0?PBHard=1" -game -CampaignPreview -NullRHI -Unattended -NoSound '-ExecCmds=Automation RunTests PushBox.Game.HardCampaign' '-TestExit=Automation Test Queue Empty'
```

### Screen Exit and Level Clear Options

Run the rendering test from the repository root at 1280 × 720 and 1720 × 720. Keep `-ForceRes` and check the screenshot dimensions in the log so automatic window resizing does not affect the result.

```powershell
$project = (Resolve-Path 'Demo/PushBox/PushBox.uproject').Path
& "$env:UE_ROOT/Engine/Binaries/Win64/UnrealEditor-Cmd.exe" $project /Game/PushBox/Maps/Game -game -Unattended -NoSound -RenderOffscreen -windowed -ForceRes -ResX=1720 -ResY=720 -CampaignPreview '-ExecCmds=Automation RunTests PushBox.Game.Finish' '-TestExit=Automation Test Queue Empty'
```

The test drops the cube and then clears the first pair of levels. Check its position on the frame before reset, its projected position on departure and arrival, locked buttons, and the return to Normal. In hands-on play, rotate the camera and fall at the edge of a large board. Check that the attachments fully leave the frame. Watch for black frames and pauses during consecutive level transitions.
