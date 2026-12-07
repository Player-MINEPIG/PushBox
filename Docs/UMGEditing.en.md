# Editing the Game UI in UMG

[简体中文](UMG界面编辑.md)

Open the project in UE 5.5.4 and go to `/Game/PushBox/Interface` in the Content Browser. After pulling a version with C++ changes, close the old editor, rebuild `PushBoxEditor`, and reopen the widget blueprints. Save blueprints only after loading the updated parent classes.

This guide follows the [Game Design Document](GDD.en.md) for module and tile names and uses the actual asset and widget names from the editor.

## Where to Make Changes

| Widget blueprint | Content you can edit in Designer |
| --- | --- |
| `WBP_Flight` | Menu, level name, compass, four direction slots, refit, and camera rotation |
| `WBP_Refit` | Heading, minimap, Done button, and face selection instructions |
| `WBP_Title` | The title `六面机巧` in `Text_Heading` under `Slot_Heading`, plus the three main buttons |
| `WBP_Menu` | Common pause menu actions |
| `WBP_Guide` | Guide heading |
| `WBP_Archive` | Archive categories and close-scroll button |
| `WBP_Floors` | Back and Standalone Levels buttons |
| `WBP_Library` | Back and New buttons |
| `WBP_TextEntry` | The `Entry` input for the level name or hint, and instructions |
| `WBP_Editor` | Back, Hint, New, Open, Undo, Redo, Save, and Playtest |

Edit static widgets in Designer. For board drawing and picking, see `Source/PushBox/UI/PBBoardScreen.cpp`. For guides, see `PBGuide.cpp` in the same directory. Check Designer and the game after editing, including clicks near widget edges at a scaled resolution.

## Moving the Minimap

1. Open `WBP_Refit` in Designer and select `Slot_Map` in the hierarchy.
2. Adjust position and size in Canvas Panel Slot. The upper-left corner defaults to (18, 62) and the size to 174 × 142. Leave room for the loadout list on the left.
3. In the class defaults, change Player Color and Exit Color under Palette. Each Surface data asset supplies its tile color.
4. Compile and save. Open Refit at the start. Check the thumbnail, click to enlarge it, and click again or press Esc to close it. You should still be able to open the map after selecting a mounting face without committing the loadout.

Maps put north at the top, south at the bottom, west on the left, and east on the right. The flight compass rotates with the camera. In the default view, north is upper left and east is upper right. World −Y is north and +X is east. Use those directions in guide text as well.

## Paginated Guide

Press Esc and open the guide from the pause menu. The left diagram shows the modules and Roller arrows needed at this stage in world directions. It keeps the orientation from that refit. After a roll or turn, continue from the cube's new orientation. The right column describes thrusts, rolls, turns, jumps, and magnetic pulls by travel direction, with landing points. Timing is in seconds at 0.5× speed, measured from the previous activation. Page with the buttons or scroll wheel. Reopening the guide in the same level restores the page number. Locally published levels use the same loadout diagrams and pagination, followed by the author's hint. Levels without recordings show the author's hint alone.

Local publish confirmation, verification status, and step editing use dynamic widgets. Button and dialog layout are in `PBBoardScreen.cpp`. Recording and result messages are in `PBHUD.cpp`. Step text entry reuses `WBP_TextEntry`. After changing the layout, run `PushBox.Game.Publish` from Title.

For a standalone level, click **Hint** (`提示`) to edit the author hint. Click **Edit Guide** (`编辑攻略`) to edit generated steps. In PIE you can write a draft with a guide to the official campaign. The official list is drawn in `PBOfficialScreen.cpp` and reuses `WBP_TextEntry` for level number entry. [Publishing and Solution Verification](LevelAuthoring.en.md#publishing-and-solution-verification) · [Editing Official Levels in UE](LevelAuthoring.en.md#editing-official-levels-in-ue)

### Updating the Original Campaign Guides

For original campaign levels without PIE overrides, `Design/course_guides.py` generates guides from Normal and Hard replays in `Course.json`. For flat levels, it derives the loadouts from movement, rolls, and turns. For vertical levels, `AIR` stores visual cues in activation order. After changing layouts or replays, regenerate all data through the [campaign workflow](LevelAuthoring.en.md#maintaining-the-original-campaign-and-regression-fixtures). To change guide text alone, run `python Design/export_boards.py` in the UE project directory to update boards and `Design/Guides.json`, then run `python Design/check_course.py` to verify them and `python Design/review_course.py` to update the walkthroughs in both languages. Edit the source of the generated files. Guide diagrams order faces east, south, west, north, top, bottom, which differs from the [Board JSON](LevelAuthoring.en.md#board-json) face index. An empty string means no module is needed. The internal ID looks up a module's icon and name and may be followed by the Roller direction. Guides omit device-specific controls.

`PBGuide.cpp` controls the two columns, pagination, and lines per page. Each refit starts a new page. Continuation pages repeat that stage's loadout diagram, and consecutive activations stay together when possible. In the Game map, use `?PBIndex=12` to check multiple refits and continuation pages in Normal 13, and `?PBIndex=28?PBHard=1` for midair actions in Hard 29. Run `PushBox.Game.Guide` with `-CampaignPreview` for screenshots of each page.

## Replacing the Background

Select an outer `Slot_` panel in Designer. Expand **Appearance → Brush → Image** and choose a texture or a material in the User Interface domain. Set **Draw As** to Box and adjust **Margin** to preserve the image corners. Clear **Image** to restore the original beveled gradient panel. **Frame → Angled** controls the bevel. You can also adjust Edge, Face, Recess, and highlight settings. Direction slot and archive category border colors respond to game state.

Runtime panels use the page's **Class Defaults → Palette → Panel Brush**. Leave it blank to use the beveled panel. Keep the brush Tint white when the image already has its own colors.

## Layout and Style Conventions

- Design at 1220 × 710. The project uses the smaller of the width and height scale factors. Also try the layout in 16:9 and ultrawide windows.
- Keep the root Canvas Panel and the names of `Slot_` widgets and `Text_` children. Keep slots as direct children of the root. Use single-point anchors, fixed sizes, position, and alignment. Manual hit areas use those values. Render transforms, stretch anchors, and automatic size do not propagate to hit areas.
- Edit a regular button's child text, font, outline brush, and color directly. New actions require C++ input handling. Place decoration inside the corresponding container.
- `Text_Level` shows the actual level name at runtime. Live content replaces the compass, direction slot, and map placeholders. Select the outer `Slot_` to move those regions or change their backing image. Direction slot icons center on the original 146 × 54 area.
- The collapsed `BodyStyle` on each page supplies the base font and size for dynamic text. Panel Fill in the class defaults controls the background of dynamic panels.
- C++ lays out map cells, projection lines, module selection, list rows, some conditional buttons, and dialogs from game data. It reuses UMG Image and TextBlock widgets for dynamic content. Input dialogs use UMG Editable Text Box. Keep the `Entry` name. Designer displays the static elements. Run the game to see the complete UI.

## Level Clear Dialog

The dialog uses `WBP_Flight` dynamic panel and text styles. `APBHUD::Flight` defines button placement and text. Disabled options have no hit area. Run `PushBox.Game.Intro` on the Game map to check the Normal clear and next-level flow. `PushBox.Game.Finish` checks falling off-screen, taking the elevator across difficulties, locked buttons, and returning to Normal. Add `-CampaignPreview` to save runtime screenshots.
