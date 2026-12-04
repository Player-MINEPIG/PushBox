"""Turn the tested Course actions into service stops and player inputs."""
SIDES = "东南西北上下"
LAND = dict(S="起点", M="装配台", E="终点电梯", A="磁锚", I="冰面",
            C="逆转座", r="翻滚换相台", x="熔丝", **{"*":"信标", "+":"换相台"})
# Each timed input has a visual cue. Delays come directly from the replay.
AIR = {
    (26,False): ["原地起跳","越过台沿，向东推入电梯"],
    (26,True): ["原地起跳","越过台沿，向东推到信标","落稳后向南跨过缺口","落稳后再次起跳","向东推上电梯"],
    (27,False): ["向北靠墙，停稳","贴东墙向上翻","翻完立刻向东推上墙顶"],
    (27,True): ["向北移出夹缝，停稳","贴东墙向上翻","翻完向北推到信标","停稳后向西冲出平台","下落到零层时向北磁引","吸稳后向西进站"],
    (28,False): ["贴墙起跳","接近最高点，沿东墙上翻","翻完向东推上墙顶信标","停稳后向南落到电梯"],
    (28,True): ["原地起跳","贴东墙向南横滚","下落经过一层时向西磁引","吸稳后向西推到信标","停稳后向西落到电梯"],
    (29,False): ["原地起跳","接近最高点，向东吸住高锚","吸稳后向东进站"],
    (29,True): ["原地起跳","接近最高点，向东吸住高锚","落稳后向南跨到信标","停稳后向南冲出平台，自由下落","高度降至约 0.4，向东吸远锚","吸稳后向南进站"],
    (30,False): ["原地起跳","接近最高点，贴东墙上翻","翻完向北吸住二层磁锚","吸稳后向东进站"],
    (30,True): ["原地起跳","接近最高点，贴东墙上翻","翻完立即向东越过墙沿","在三层向北磁引","吸稳后向东跨到信标","停稳后向东落到电梯"],
}


def diagram(parts):
    faces = [""] * 6
    for key,(face,arrow) in parts.items():
        assert not faces[face]
        faces[face] = str(key) + (SIDES[arrow] if arrow is not None else "")
    return faces


def air(n,hard,actions):
    cues = AIR[n,hard]
    parts,steps = {},[]
    delay = 0
    for a in actions:
        if a[0] in "mr":
            dirs = ["ESWNUD".index(c) for c in a[2:]]
            parts[int(a[1])+1] = (dirs[0],dirs[1] if len(dirs)>1 else None)
        elif a.startswith("t"):
            delay = int(a[1:])
        elif a.startswith("f"):
            key = int(a[1])+1
            assert key in parts
            prefix = f"约 {delay/60:.1f} 秒后" if 0<delay<110 else ""
            cue = cues[len(steps)]
            for wait in ("落稳后","停稳后","吸稳后"):
                if cue.startswith(wait):
                    prefix += wait
                    cue = cue[len(wait):]
                    break
            steps.append(f"{prefix}按 {key}，{cue}")
            delay = 0
        else:
            assert a.startswith("at")
    assert len(cues)==len(steps)
    return [dict(stop="起点",faces=diagram(parts),steps=steps)]


def flat(plan):
    tiles = {(x,y):t for x,y,t in plan["cells"]}
    sockets = set(map(tuple,plan["sockets"]))
    vectors = ((1,0),(0,1),(-1,0),(0,-1))
    pos = next(p for p,t in tiles.items() if t=="S")
    parts, stages = {}, []
    steps = []

    def fit(key,face,arrow=None):
        nonlocal steps
        assert tiles[pos] in "SM"
        if steps:
            finish()
            steps = []
        for k in list(parts):
            if parts[k][0]==face:
                del parts[k]
        parts[key] = (face,arrow)

    def finish():
        stages.append(dict(stop=stop,faces=diagram({k:initial[k] for k in used}),steps=steps))

    def rotate(cycle):
        def turn(d):
            return cycle[(cycle.index(d)+1)%4] if d in cycle else d
        for k,(face,arrow) in parts.items():
            parts[k] = (turn(face),turn(arrow))

    actions = list(plan["actions"])
    while actions:
        a = actions.pop(0)
        op = a[0]
        d = int(a[1]) if len(a)==2 else 0
        opposite = (d+2)%4
        if op in "FTAVUNG":
            key,face = dict(F=(1,opposite),T=(1,4),A=(5,d),V=(4,d),U=(4,4),N=(3,d),G=(3,5))[op]
            fit(key,face)
            continue
        if op=="L" or (a.startswith("R") and a!="Rush4" and tiles[pos] in "SM"):
            fit(2,5,d)
            if op=="L":
                continue
        if not steps:
            initial,used = parts.copy(),set()
            stop = LAND[tiles[pos]]
        key = dict(Y=3,J=4,Q=5,R=2).get(op,1) if a!="Rush4" else 1
        used.add(key)
        if op=="Y":
            assert parts[3][0]==5 and (tiles[pos]=="C" or pos in sockets)
            reverse = tiles[pos]=="C"
            rotate([0,3,2,1] if reverse else [0,1,2,3])
            steps.append("按 3，在转座上"+("逆" if reverse else "顺")+"时针转一次")
            continue
        assert parts[key][0]=={1:opposite,2:5,4:d,5:d}[key], (a,pos,parts)
        direction = SIDES[d]
        dx,dy = vectors[d]
        distance = 1
        if key==2:
            assert parts[2][1]==d
            rotate([4,d,5,opposite])
            line = f"按 2，向{direction}翻滚"
        elif key in (4,5):
            distance = 2 if key==4 else 4
            line = f"按 {key}，向{direction}"+("跨过缺口" if key==4 else "磁引")
        elif op=="P":
            while actions and actions[0]==a and tiles[pos[0]+distance*dx,pos[1]+distance*dy] not in "*E":
                actions.pop(0)
                distance += 1
            line = f"向{direction}推进，按 1" + (f" 共 {distance} 次" if distance>1 else "")
        elif op in "ZW":
            distance = 2 if op=="Z" else 3
            line = f"按 1 一次，向{direction}滑行 {distance} 格"
        else:
            distance,ticks = {"Coast6":(6,150),"Coast7":(7,108),"Rush4":(4,100),
                              "K":(3,290),"D":(4,108),"I":(4,290),"B":(6,108)}[a if len(a)>2 else op]
            steps.append(f"按 1，向{direction}滑行")
            line = f"约 {ticks/60:.1f} 秒后再按 1"
            if op=="K":
                line += "，等方块弹回停稳"
            if op=="B":
                steps.append(line)
                line = "约 4.8 秒后再按 1，继续前进"
        pos = (pos[0]+distance*dx,pos[1]+distance*dy)
        mark = LAND.get(tiles[pos])
        if pos in sockets and actions[:1]==["Y"]:
            mark = "转座"
        steps.append(line+(f"，到{mark}" if mark else ""))
    assert tiles[pos]=="E"
    finish()
    return stages


def guide(row,hard):
    plan = row["hard" if hard else "normal"]
    stages = air(row["n"],hard,plan["actions"]) if row["n"]>=26 else flat(plan)
    if row["n"]==1:
        stages[0]["steps"][:0] = ["点击改装组件，选西面，安装推进器并完成改装",
                                  "喷口朝西，方块就向东移动"]
    for i,stage in enumerate(stages):
        stage["stop"] = f"第 {i+1} 次装配  ·  "+stage["stop"]
        assert stage["steps"] and any(stage["faces"])
    return stages
