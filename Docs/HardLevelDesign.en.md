# Hard Level Design and Playtesting

[简体中文](困难关设计与验收.md)

See the [Game Design Document](GDD.en.md) for terminology and clear conditions. This page describes the decisions each level is designed to test. See the [campaign walkthroughs](PairedCampaignReview.en.md) for step-by-step examples.

## Playtest Findings

Players reported that most Hard levels in an earlier build could be solved with the Normal plan. Level 5 worked well. Level 6 needed rework. That feedback applies to the build they played. The revised layouts still need player acceptance.

**Level 5 rewarded planning before moving.** The player reads the gate colors and sees that the route beyond the blue gate is open now and will close after a phase change. The beacon is at the end of a blind alley with no workshop. Before leaving, the player has to order the visits and save a move for the return trip. They can thrust in and roll out, or put the Thruster on top, roll in, and thrust out. Keep that need to plan ahead in other Hard levels and vary the geometry.

The old level 6 reused the Normal loadout, thrust on ice, bounce, and roll, then added a thrust after landing. The sequence grew longer while the plan stayed the same. The revised layout replaces the fixed barrier with a passable blue gate. The player must recognize the need to close it, plan a loadout to reach the switch and return to the start, then stop next to the side path using the gate.

Earlier feedback on levels 12, 13, 15, and 16 also applies to later designs. A single looping path, a workshop at every corner, or two independently solvable puzzles in a row all reduce the need to plan. In the revised level 16, the initial slide distance determines whether the second stretch has enough runway, so the two decisions affect each other.

## Design Guidelines

1. Write down what the Normal level tests and the first place its plan breaks in Hard. Keep the core Normal skill. Similar geometry is fine. A few changed cells should be enough to make the player reconsider.
2. Make the wrong choice tempting and its consequences visible on the board. Favor interactions between direction, speed, gate color, single-use routes, and mounting faces. Keep clear conditions visible.
3. Check the purpose of every workshop. If an existing module, roll, or socket can handle the turn, first try replacing the workshop with a normal tile. Keep workshops that let the player plan a whole new stretch.
4. Mirroring, extending, repeating the same action, or adding an independent puzzle at the end is insufficient by itself. Restrict modules where needed and verify that the restriction leads to a new solution.
5. Award each module after the starting Thruster one level before its first use. On the Normal route, give players one level to get familiar, several to master it on different terrain, and then combine it with familiar modules. Hard can ask for more foresight using modules already earned.
6. Record key steps in terms of what the player sees, expects, chooses, experiences, and corrects. If two decisions are identical after changing the coordinates and names, count them as the same reasoning. Use each reasoning sequence at most three times. Assess this in playtesting as well as reviewing action sequences.

## Decisions to Test in Each Pair

Let the player try independently, then ask where they first changed their plan. These are design intentions. Alternate solutions are possible.

| Level | Normal | What Hard asks the player to reconsider |
| --- | --- | --- |
| 1 | Mount the Thruster for the desired thrust direction | Head away from the exit to light the beacon first, then refit for the return |
| 2 | Increase slide distance using ice | Slide past a phase switch on the way out and stop on it on the return |
| 3 | Thrust again while still moving | Change where you accelerate to clear the speed bump and preserve the gate color |
| 4 | Roll at the corner | Work backward from two beacons to decide where to change lanes and preserve your thrust direction after rolling |
| 5 | Plan a round trip into the dead end before leaving the start | Pass the blue gate before switching phase to avoid sealing off a beacon |
| 6 | Use an obstacle to stop at the edge of the ice | Close the blue gate so it stops you beside the side path |
| 7 | Change heading with the Turntable | Enter the central socket twice from different directions |
| 8 | Use a closed gate to stop, then open it | Use the same gate for passage on the way out and braking on the return |
| 9 | Light the nearby beacon before crossing the fuse | Change lanes one cell earlier and save the fuse for the return trip |
| 10 | Visit the blue-gate side before switching phase | Plan a route back to the switch at the fork because the far end has no workshop |
| 11 | Pass the same tile twice, sliding through once and stopping once | Reverse the order of the stop and slide |
| 12 | Assign an outward and return route based on gate color | Switch bridges and save the beacon for the return |
| 13 | Plan roll locations across multiple visits to the center | Go straight on the first visit, then roll before or after the gate depending on its color |
| 14 | Roll to put the Turntable on the bottom | Detour to switch phase first and turn on the second visit to the central socket |
| 15 | Distinguish rolling onto and sliding across `R+` | Roll on a normal tile to preserve blue first, then roll onto `R+` later |
| 16 | Let the first slide set the runway for the second | Thrust again sooner, avoid `R+` on both sides, and prepare to put the Turntable on the bottom after a roll |
| 17 | Cross a one-cell gap | Jump to a socket first, then repeatedly change the Gap Jumper's heading to light the beacon |
| 18 | Refit at the far side and return the same way | With no workshop at the far side, line up the post-switch return landing point before leaving |
| 19 | Put the Gap Jumper and Thruster on perpendicular faces | Turn before jumping to avoid a near landing that skips the beacon |
| 20 | Line up with a magnetic anchor | Jump across and turn first to avoid an obstruction |
| 21 | Use the Magnet, turn, and stop on a brake tile | Work backward from the second pull and final slide to choose the loadout |
| 22 | Roll to point the Gap Jumper at the gap | Use the same roll to put the Turntable on the bottom, then turn to align both the Gap Jumper and Magnet |
| 23 | Plan the order of visits to each side based on gate color | Visit the amber side first, then return to restore blue before using the Magnet |
| 24 | Plan the latter half of the route before leaving the workshop | Mount the Thruster and Gap Jumper perpendicular to each other before crossing the fuse |
| 25 | Use the Gap Jumper and Magnet for different distances | Roll at the start and predict where all five modules face after rolling and turning |
| 26 | Jump and thrust sideways to gain height | Use the Gap Jumper to go south and reuse eastward thrust on both climbs |
| 27 | Roll up a wall to move the bottom Thruster to a side face | Leave the narrow gap first, light the beacon, then move sideways and use the Magnet while falling |
| 28 | Scale a wall to light the beacon at the top | Roll sideways on the wall to change columns and use the Magnet while falling through the target height |
| 29 | Rise to the target height before using the Magnet | Leave the platform first on the second pull, then fall to bypass the near anchor |
| 30 | Jump, roll up the wall, and use the Magnet in the same column | Move sideways into another column after the roll, then use the Magnet and jump across to the beacon |

Level 16 also supports a timing check for the second thrust. In earlier replays recorded at 120 physics ticks per second, firing again at ticks 132–171 after the first thrust stopped the cube on the sixth cell. Firing at ticks 92–131 stopped it on the seventh. Recheck these windows after changing movement parameters. During playtests, watch whether players can choose when to fire based on position and deceleration.

## Level-by-Level Acceptance

The [Paired Campaign Review](PairedCampaignReview.en.md) lists loadouts and example routes for both difficulties by chapter, plus search results for the first five chapters. On the first playthrough, solve independently before comparing with the examples. Record the level, difficulty, first departure from the original plan, visible clues, consequences of mistakes, and alternate solutions. If you find a detour, say whether it skips the decision the level is designed to test.

`Design/check_course.py` keeps a failure route for Hard levels 7, 9, 14, and 18. It checks, respectively, heading straight for a locked elevator, spending the fuse bridge too soon, rolling onto the phase switch too early, and jumping back from the far side too soon. The search verifies that each route is reachable and cannot be cleared by continuing from that state. This applies to the resting-cell model without restarts.

- Try the Normal strategy first, including equivalent rotations, reflections, and omitted incidental moves. Rework a Hard layout that still clears with the same reasoning.
- Use grid search to check required actions, mechanisms that can be bypassed, and module restrictions. Replay in UE to verify continuous speed, cooldown, loadout, and clears. Levels 3 and 6 have failure-route tests for thrusting too early and closing the blue gate, and for sliding past the beacon with the blue gate open, respectively.
- During player playtests, record where players first stop to think, their mistaken expectations, and how they change their loadout or route after noticing a clue. Keep iterating if success comes from repeated inputs or guessing the timing. Automation verifies how rules and routes behave. Player decisions need direct observation.

## Chapter 6: Vertical Routes

Playtesters found a route around the tier-two wall in old Normal 28. Old Hard 27 only changed the direction of the wall roll, and old Hard 30 still allowed the same straight ascent as Normal. Hard 28 worked well because the player predicts the orientation after a roll, then decides how to align a magnetic anchor during the fall. Try bypassing added tiles and reusing the original action sequence when assessing these designs.

Use UE replays to check clears and incorrect actions. During player playtests, record whether players can predict the post-roll orientation, identify the magnetic anchor's column, and reliably execute a route they understand at 0.5×. A passing replay establishes that the example route works.
