"""Turn the tested Course actions into service stops and player inputs."""
SIDES = "东南西北上下"
LAND = dict(S="起点", M="装配台", E="终点电梯", A="磁锚", I="冰面",
            C="逆转座", r="翻滚换相台", x="熔丝", **{"*":"信标", "+":"换相台"})
# Each timed input has a visual cue. Delays come directly from the replay.
AIR = {
    (26,False): ["向上推进，原地起跳","越过台沿时向东推进，落到电梯"],
    (26,True): ["向上推进，原地起跳","越过台沿时向东推进，落到信标","停稳后向南跨越缺口","停稳后向上推进，再次起跳","向东推进，落到电梯"],
    (27,False): ["向北推进，停在东墙旁","贴东墙向上翻滚","原底面转向西，向东推进至墙顶"],
    (27,True): ["向北推进，离开夹缝","贴东墙向上翻滚","向北推进至信标","停稳后向西推进，离开平台","下落至零层时向北磁引","停稳后向西推进至电梯"],
    (28,False): ["向上推进，贴墙起跳","接近最高点时贴东墙向上翻滚","原底面转向西，向东推进至墙顶信标","停稳后向南推进，落到电梯"],
    (28,True): ["向上推进，原地起跳","贴东墙向南翻滚","下落经过一层时向西磁引","停稳后向西推进至信标","停稳后向西推进，落到电梯"],
    (29,False): ["向上推进，原地起跳","接近最高点时向东磁引至一层","停稳后向东推进至电梯"],
    (29,True): ["向上推进，原地起跳","接近最高点时向东磁引至一层","停稳后向南跨越缺口，点亮信标","停稳后向南推进，离开平台自由下落","高度降至约 0.4 时向东磁引至远锚","停稳后向南推进至电梯"],
    (30,False): ["向上推进，原地起跳","接近最高点时贴东墙向上翻滚","向北磁引至二层磁锚","停稳后向东推进至电梯"],
    (30,True): ["向上推进，原地起跳","接近最高点时贴东墙向上翻滚","向东推进，越过墙沿","在三层向北磁引","停稳后向东跨越缺口，点亮信标","停稳后向东推进，落到电梯"],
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
            prefix = f"约 {delay/60:.1f} 秒后，" if 0<delay<110 else ""
            cue = cues[len(steps)]
            verb = {1:"推进",2:"翻滚",4:"跨越",5:"磁引",6:"推进"}[key]
            assert verb in cue, (n,hard,key,cue)
            steps.append(prefix+cue)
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
            steps.append("在转座上启动回转盘，"+("逆" if reverse else "顺")+"时针旋转 90°")
            continue
        assert parts[key][0]=={1:opposite,2:5,4:d,5:d}[key], (a,pos,parts)
        direction = SIDES[d]
        dx,dy = vectors[d]
        distance = 1
        if key==2:
            assert parts[2][1]==d
            rotate([4,d,5,opposite])
            line = f"向{direction}翻滚"
        elif key in (4,5):
            distance = 2 if key==4 else 4
            line = f"向{direction}"+("跨越缺口" if key==4 else "磁引")
        elif op=="P":
            while actions and actions[0]==a and tiles[pos[0]+distance*dx,pos[1]+distance*dy] not in "*E":
                actions.pop(0)
                distance += 1
            line = f"向{direction}推进 {distance} 格"
        elif op in "ZW":
            distance = 2 if op=="Z" else 3
            line = f"向{direction}推进一次，滑行 {distance} 格"
        else:
            distance,ticks = {"Coast6":(6,150),"Coast7":(7,108),"Rush4":(4,100),
                              "K":(3,290),"D":(4,108),"I":(4,290),"B":(6,108)}[a if len(a)>2 else op]
            steps.append(f"向{direction}推进一次，开始滑行")
            line = f"约 {ticks/60:.1f} 秒后，再次向{direction}推进"
            if op=="K":
                line += "，等方块弹回停稳"
            if op=="B":
                steps.append(line)
                line = f"约 4.8 秒后，再次向{direction}推进"
        pos = (pos[0]+distance*dx,pos[1]+distance*dy)
        mark = LAND.get(tiles[pos])
        if pos in sockets and actions[:1]==["Y"]:
            mark = "转座"
        steps.append(line+(f"，抵达{mark}" if mark else ""))
    assert tiles[pos]=="E"
    finish()
    return stages


def guide(row,hard):
    plan = row["hard" if hard else "normal"]
    stages = air(row["n"],hard,plan["actions"]) if row["n"]>=26 else flat(plan)
    if row["n"]==1:
        stages[0]["steps"][:0] = ["在起点改装，将推进器安装在西面",
                                  "确认喷口朝西，完成装配"]
    for i,stage in enumerate(stages):
        stage["stop"] = f"第 {i+1} 次装配  ·  "+stage["stop"]
        assert stage["steps"] and any(stage["faces"])
        assert all(not any(word in step for word in ("按","点击","鼠标","键盘","手柄")) for step in stage["steps"])
    return stages
