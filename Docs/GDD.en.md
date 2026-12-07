# Six Faces Game Design Document

[简体中文](GDD.md)

Six Faces is a single-player sci-fi Sokoban-inspired game built around modules and tiles. The player controls a cube with six faces that can hold modules. Each move can change the actions available next. The player reads the board, decides what to fit to each face, and carries out the plan.

## Objectives

**Within a level**, come to rest on every beacon tile to light it, then reach the exit. With no beacons, go straight to the exit. You can pass over the gray exit elevator. Touch it once it turns gold to clear the level.

**The initial campaign** has six chapters of five levels, each with Normal and Hard layouts. The main goal is to learn every module along the Normal route and clear level 30. Hard layouts let players solve new puzzles with the same abilities. Players can create, verify, and play standalone levels separately from campaign progress.

## Core Loop

1. **Read the board.** Find the start, beacons, and exit. Where can you stop or refit? Which routes can you use only once? Click unfamiliar tiles to look them up in the archive.
2. **Plan the route.** Work backward from the next required stop. Decide which module you need for the last move and where it should face, then work out how earlier rolls and turns will bring it there.
3. **Refit the cube.** Come to rest on the start or a workshop tile. Unfold the six faces, assign modules, and adjust the Roller arrow. Consider the outward and return trips before leaving.
4. **Act and observe.** Activate modules and watch orientation, slide distance, cooldown, and tile changes. Replan at your next refit stop.
5. **Adjust or clear.** Compare the expected and actual landing points. Decide whether to change the route, mounting face, or timing. Recover in place, restart, or consult the step-by-step guide. After clearing, choose the next level or the other difficulty.

For example, in Normal level 5, the beacon sits at the end of a dead end with no refit tile. A Thruster alone can get you there but cannot get you back along the same route. You can thrust in and roll back, or mount the Thruster on top, roll in to bring it to a side face, and thrust back. The Hard layout adds gates, so you also have to decide where to go first.

## Terminology

| Term | Meaning |
| --- | --- |
| Cube, mounting face | The cube is the player-controlled object. Each face holds at most one module. Mounting faces rotate with the cube. World directions stay fixed. |
| Module | A device fitted to the cube and activated by the player. The player can own several copies of a type. Each instance is tracked in inventory. |
| Refit, loadout | Refitting means installing, removing, or swapping modules, or adjusting a Roller arrow. The loadout is the resulting configuration. |
| Tile | A piece of flooring at a board coordinate. Tiles determine support, sliding, or trigger rules. An empty cell has no tile, so the cube may fall. |
| Tile modifier | An extra rule layered onto a tile, such as a turn socket or roll contact. The tile keeps its base type. |
| Board, level | The board is the spatial arrangement of tiles. The level also defines available modules, the initial loadout, and hints. Normal and Hard variants with the same level number have separate boards. |

**Where can you refit?** The start tile is where the cube enters the level. Workshop tiles (asset name `Workshop`) let the player refit along the route. Both require the cube to come to rest.

Diagrams put north at the top, south at the bottom, west on the left, and east on the right. Use the compass to confirm world directions after rotating the camera. Use the full module names below. A nozzle is the outward-facing end of a Thruster. A Roller arrow shows its roll direction. The two indicate movement in different ways.

## Core Mechanics

Click a module on the cube or its UI icon, or use WASD to activate the modules in the corresponding direction slots. W is the top face, S the bottom, and A and D the left and right sides visible from the current camera. The left and right assignments change as the camera rotates. Rolls change mounting orientation, so the same Thruster can send the cube in a different direction the next time you fire it.

### Five Modules

| Module | Effect | What to consider |
| --- | --- | --- |
| Thruster | Applies force away from the mounting face. A west-facing Thruster pushes east, and one on the bottom pushes up. | On ice, a second thrust before stopping extends the slide. A Thruster also changes motion in midair. |
| Roller | Rolls along the arrow while against a floor or wall, rotating the cube 90°. Use Q/E during refit to adjust the arrow. | Check support at the landing point, where the other modules will face, and whether the cube will hit a wall mid-roll. |
| Turntable | Turns the cube 90° in place in the direction shown by a turn socket. The cube must be stopped on the socket with the module facing down. | Use it once per visit. Leave and come back to turn again. |
| Gap Jumper | From rest, crosses a one-cell gap in the horizontal direction of its mounting face, lands on the far side, and keeps its orientation. | Check whether you can enter the far tile and keep moving after landing. |
| Magnet | Pulls the cube toward a magnetic anchor in the direction of its mounting face. | Alignment, height, and intermediate obstructions determine whether it can reach the target. |

For eastward movement, mount a Thruster on the west face or a Gap Jumper or Magnet on the east face. The Turntable uses a turn socket on the floor. The Magnet uses a magnetic anchor tile.

### How Tiles Shape the Route

- **Support and speed.** Starting from rest on a normal tile, one thrust usually moves the cube one cell. Ice and glide tiles extend the slide, while brake tiles help it stop. A speed bump can bounce the cube back when it approaches too slowly. The side of an elevated tile can support a wall roll.
- **Stopping and passing.** To light a beacon, come to rest on it. Come to rest on a standard phase switch (`+`) to toggle between blue and amber. Gates of the active color are open. A closed gate can act as a brake.
- **Entry method.** A phase switch with a roll contact displays `R+` and switches phase only on roll entry. Sliding onto it and stopping leaves the phase unchanged. Standalone roll contacts and numbered tiles are used for optional inspections.
- **Route consumption.** A fuse tile allows one entry. Using it on the way out means finding another way back.

During ordinary play, falling returns the cube to the start and resets the board mechanisms. During publish recording, a fall restarts from the initial loadout. Pressing R also restores the loadout from level entry. Select 0.5×, 1×, or 2× speed. Movement, elevator travel, and cooldown share simulation time. Timings in the pause-menu guide assume 0.5× speed.

## Player-Created Levels

Authors can draw a board, save, playtest, and refine it without writing a solution first. To publish, the author clears the level once. The game records the solution, replays it from the start, and generates a guide with loadout diagrams. Authors can edit the step text. Players can try their own route and open the guide if they get stuck.

Publish verification establishes that at least one route works. Playtesting is still needed to judge difficulty, readability, and alternate solutions. This version supports local publishing and play. See [Publishing and Solution Verification](LevelAuthoring.en.md#publishing-and-solution-verification) for the steps.

## Intended Player Experience

Use players' choices and explanations to assess these design goals in playtests.

| Experience | Design tools | What to watch during playtests |
| --- | --- | --- |
| Read the next move | Direction arrows, compass, tile archive, gate colors, and elevator state give clues. | After the first failure, can the player explain which expectation was wrong? |
| Plan a stretch of the route | Place workshops selectively and make rolling solve both movement and orientation. | Before leaving the start, does the player consider the return route or the next turn? |
| Execute a plan once it makes sense | Allow slow motion, quick retries, and step-by-step help on demand. | Can the player reproduce the move from tile position, a platform edge, or height? If they can only guess the delay, review the timing. |
| Discover something on a replay | Keep familiar mechanics in Hard levels, change a few key conditions, and allow alternate solutions. | Can the player explain where the Normal solution breaks and why they have to change the plan? |

## Campaign Progression

| Levels | Chapter | Decisions players learn |
| --- | --- | --- |
| 1–5 | Ignition and Rolling | Observe thrust direction, slide distance, and remaining speed. From level 4, use the Roller to change landing point and orientation. |
| 6–10 | Turning and Circuits | Use an obstacle to stop at the edge of the ice. From level 7, use the Turntable on sockets to change heading. |
| 11–15 | Routes and Refitting | Distinguish sliding through, stopping, and rolling in. Decide when to switch phase and which route to keep for the return trip. |
| 16–20 | Gaps and Magnetic Pull | Leave room for a second acceleration. Use the Gap Jumper from level 17 and line up the Magnet with distant anchors from level 20. |
| 21–25 | Combined Maneuvers | Work backward from the far side to assign several mounting faces. Predict directions after rolling and turning. |
| 26–30 | Vertical Routes | Use a second Thruster to jump and thrust sideways, roll on walls, and line up magnetic anchors while rising or falling. |

## Progress and Replay

Normal level 1 is open by default. Clearing Normal level N unlocks its Hard variant and the next Normal level. Clearing Normal levels 3, 6, 16, 19, and 25 awards, in order, the Roller, Turntable, Gap Jumper, Magnet, and second Thruster. Chapter 6 makes six modules available across five types.

The game records a clear when you reach the open exit. Return to the title or level select screen, change difficulty, or advance to the next unlocked level. After clearing a Normal layout, you can challenge the Hard layout with the same number. After clearing a Hard layout, you can return to the most recently entered Normal level.

**The module inventory follows the player.** Manual level selection and difficulty switches keep earned modules. Advancing within the same difficulty also carries over the loadout. If all levels are unlocked and you skip ahead, the game temporarily fills any shortage against that level's target count for each module type. A target of two Thrusters gives a player who owns one a temporary second. A player who owns three keeps all three. Temporary modules stay out of the permanent inventory.

**Mid-level pickups.** Enter a tile with a module to pick it up automatically. Flying over it does not count. The module immediately appears in the level inventory. Fit and use it after stopping on a start or workshop tile. Each item can be claimed once. Restarting restores the entry state, and leaving the level discards unbanked pickups. Clear the level to keep them permanently. Replays cannot award the same pickup again. Standalone play uses a separate inventory.

Normal and Hard share a level number. Authors can make either variant first. The missing variant stays unavailable while the existing levels remain playable in sequence.

See [Hard Level Design and Playtesting](HardLevelDesign.en.md) for level design and playtest criteria. See [Level Authoring and Extension](LevelAuthoring.en.md) for the editing workflow and data format.
