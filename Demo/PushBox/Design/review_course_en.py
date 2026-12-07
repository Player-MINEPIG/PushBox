"""English wording for the generated campaign review."""
import re


CHAPTERS = {
    "点火与翻身": "Ignition and Rolling",
    "转向与回路": "Turning and Circuits",
    "路径与装配": "Routes and Refitting",
    "跨隙与磁引": "Gaps and Magnetic Pull",
    "综合航行": "Combined Maneuvers",
    "立体航道": "Vertical Routes",
}
TITLES = {
    "点火": "Ignition",
    "冰上多一格": "One More Cell on Ice",
    "趁还在滑": "While Still Sliding",
    "把底面翻过来": "Roll the Bottom Face Over",
    "没有工位的尽头": "A Dead End with No Workshop",
    "冰缘翻身": "Roll at the Edge of the Ice",
    "转座试车": "Turn Socket Trial",
    "借门刹车": "Brake Against a Gate",
    "熔丝留路": "Save the Fuse for Later",
    "双相归港": "Docking in Two Phases",
    "经过与停靠": "Pass Through and Come to Rest",
    "留一座桥": "Keep a Bridge Open",
    "同路异相": "Same Route, Different Phase",
    "翻面接盘": "Roll into Position for a Turn",
    "翻入才换相": "Roll In to Switch Phase",
    "给第二次点火留距离": "Leave Room for the Second Thrust",
    "跨隙试航": "Gap Jump Trial",
    "原路跨回": "Jump Back the Same Way",
    "侧向起跳": "Jump Sideways",
    "第一枚磁锚": "The First Magnetic Anchor",
    "双轴牵引": "Pull Along Two Axes",
    "把顶面送到前方": "Bring the Top Face Forward",
    "门色随跳": "Gate Colors Across the Gap",
    "归航窗口": "A Window to Return",
    "五面归航": "Five Modules for the Way Home",
    "离地点火": "Lift-Off",
    "墙是支点": "Use the Wall for Leverage",
    "落差换道": "Change Lanes While Falling",
    "空中接驳": "Midair Transfer",
    "借壁升轨": "Climb to the Upper Route",
}
EVENTS = {
    "r": "roll in to switch phase", "p": "slide across a phase switch with a roll contact",
    "Q": "use the Magnet", "C": "use a counterclockwise turn socket", "~": "glide",
    "B": "brake", "T": "roll the top Thruster onto a side face",
    "g": "slide across a phase switch without stopping", "P": "thrust", "R": "roll",
    "Y": "turn", "J": "jump a gap", "I": "slide on ice", "!": "clear a speed bump",
    "*": "light a beacon", "+": "switch phase", "a": "pass an amber gate", "b": "pass a blue gate",
    "x": "cross a fuse", "M": "visit a workshop", "S": "visit the start", "d": "pass through the exit elevator",
    "H": "roll sideways and preserve lateral thrust", "U": "roll to redirect the top-mounted Gap Jumper",
    "V": "jump sideways and preserve lateral thrust", "c": "revisit a socket and turn again",
}
DIRECTIONS = dict(zip("东南西北上下顶底", ("east", "south", "west", "north", "up", "down", "top", "bottom"), strict=True))
MODULES = dict(zip("123456", ("Thruster", "Roller", "Turntable", "Gap Jumper", "Magnet", "second Thruster"), strict=True))
STOPS = {
    "起点": "the start", "装配台": "the workshop", "终点电梯": "the exit elevator",
    "磁锚": "the magnetic anchor", "冰面": "the ice", "逆转座": "the counterclockwise turn socket",
    "翻滚换相台": "the phase switch with a roll contact", "熔丝": "the fuse", "信标": "the beacon",
    "换相台": "the phase switch", "转座": "the turn socket",
}

# These cues come from the original guide. Keep them keyed by source text so a
# change in a recorded cue requires reviewing its translation before generating.
CUES = {
    "在起点改装，将推进器安装在西面": "Refit at the start and mount the Thruster on the west face",
    "确认喷口朝西，完成装配": "Confirm that the nozzle points west and finish the refit",
    "在转座上启动回转盘，顺时针旋转 90°": "Use the Turntable on the socket to turn 90° clockwise",
    "在转座上启动回转盘，逆时针旋转 90°": "Use the Turntable on the socket to turn 90° counterclockwise",
    "向上推进，原地起跳": "Thrust up to jump in place",
    "越过台沿时向东推进，落到电梯": "Thrust east as you clear the ledge and land on the elevator",
    "越过台沿时向东推进，落到信标": "Thrust east as you clear the ledge and land on the beacon",
    "停稳后向南跨越缺口": "Once stopped, jump south across the gap",
    "停稳后向上推进，再次起跳": "Once stopped, thrust up to jump again",
    "向东推进，落到电梯": "Thrust east and land on the elevator",
    "向北推进，停在东墙旁": "Thrust north and stop beside the east wall",
    "贴东墙向上翻滚": "Roll up the east wall",
    "原底面转向西，向东推进至墙顶": "With the original bottom face now pointing west, thrust east onto the top of the wall",
    "向北推进，离开夹缝": "Thrust north out of the narrow gap",
    "向北推进至信标": "Thrust north to the beacon",
    "停稳后向西推进，离开平台": "Once stopped, thrust west off the platform",
    "下落至零层时向北磁引": "As you fall to tier zero, use the Magnet to pull north",
    "停稳后向西推进至电梯": "Once stopped, thrust west to the elevator",
    "向上推进，贴墙起跳": "Thrust up along the wall",
    "接近最高点时贴东墙向上翻滚": "Near the top of the jump, roll up the east wall",
    "原底面转向西，向东推进至墙顶信标": "With the original bottom face now pointing west, thrust east to the beacon on top of the wall",
    "停稳后向南推进，落到电梯": "Once stopped, thrust south and land on the elevator",
    "贴东墙向南翻滚": "Roll south along the east wall",
    "下落经过一层时向西磁引": "Use the Magnet to pull west as you fall through tier one",
    "停稳后向西推进至信标": "Once stopped, thrust west to the beacon",
    "停稳后向西推进，落到电梯": "Once stopped, thrust west and land on the elevator",
    "接近最高点时向东磁引至一层": "Near the top of the jump, use the Magnet to pull east to tier one",
    "停稳后向东推进至电梯": "Once stopped, thrust east to the elevator",
    "停稳后向南跨越缺口，点亮信标": "Once stopped, jump south across the gap to light the beacon",
    "停稳后向南推进，离开平台自由下落": "Once stopped, thrust south off the platform and fall",
    "高度降至约 0.4 时向东磁引至远锚": "When the height drops to about 0.4, use the Magnet to pull east to the far anchor",
    "停稳后向南推进至电梯": "Once stopped, thrust south to the elevator",
    "向北磁引至二层磁锚": "Use the Magnet to pull north to the tier-two anchor",
    "向东推进，越过墙沿": "Thrust east past the edge of the wall",
    "在三层向北磁引": "At tier three, use the Magnet to pull north",
    "停稳后向东跨越缺口，点亮信标": "Once stopped, jump east across the gap to light the beacon",
    "停稳后向东推进，落到电梯": "Once stopped, thrust east and land on the elevator",
}
FLAT_MOVES = {
    "推进一次，开始滑行": "Thrust {direction} once to begin sliding",
    "推进一次，滑行 {cells} 格": "Thrust {direction} once and slide {distance}",
    "推进 {cells} 格": "Thrust {direction} {distance}",
    "推进": "Thrust {direction} again",
    "推进，等方块弹回停稳": "Thrust {direction} again and wait for the cube to bounce back and stop",
    "翻滚": "Roll {direction}",
    "跨越缺口": "Jump {direction} across the gap",
    "磁引": "Use the Magnet to pull {direction}",
}


def translate_step(step):
    timing = re.match(r"约 (\d+\.\d+) 秒后，(?:再次)?", step)
    if timing:
        step = step[timing.end():]
    if step in CUES:
        line = CUES[step]
    else:
        action, _, landing = step.partition("，抵达")
        move = re.fullmatch(r"向([东南西北])(.+)", action)
        if move is None:
            raise ValueError(f"Missing English walkthrough cue for {step!r}")
        direction, wording = move.groups()
        cells = re.search(r"(\d+) 格", wording)
        distance = ""
        if cells:
            count = int(cells[1])
            distance = f"{count} {'cell' if count == 1 else 'cells'}"
            wording = wording[:cells.start()] + "{cells} 格" + wording[cells.end():]
        if wording not in FLAT_MOVES:
            raise ValueError(f"Missing English walkthrough move for {step!r}")
        line = FLAT_MOVES[wording].format(direction=DIRECTIONS[direction], distance=distance)
        if landing:
            if wording == "推进，等方块弹回停稳":
                line += f" on {STOPS[landing]}"
            else:
                line += f" to reach {STOPS[landing]}"
    if timing:
        line = f"After about {timing[1]} seconds, {line[0].lower()}{line[1:]}"
    return line + "."


def walkthrough(stages):
    for stage in stages:
        number, stop = re.fullmatch(r"第 (\d+) 次装配  ·  (.+)", stage["stop"]).groups()
        mounts = []
        for face, code in zip("东南西北顶底", stage["faces"], strict=True):
            if code:
                arrow = f" (arrow {DIRECTIONS[code[1:]]})" if code[1:] else ""
                mounts.append(f"{DIRECTIONS[face]} face: {MODULES[code[0]]}{arrow}")
        yield f"**Refit {number} at {STOPS[stop]}** · " + ", ".join(mounts)
        yield ""
        yield from (f"{i}. {translate_step(step)}" for i, step in enumerate(stage["steps"], 1))
        yield ""


def search_result(result):
    base, extra, normal_states, hard_states = result
    common = " → ".join(EVENTS[event] for event in base)
    additional = " → ".join(EVENTS[event] for event in extra)
    return (f"Both difficulties require this sequence: **{common}**. "
            f"Hard also requires **{additional}**. "
            f"The search enumerated {normal_states:,} Normal states and {hard_states:,} Hard states.")
