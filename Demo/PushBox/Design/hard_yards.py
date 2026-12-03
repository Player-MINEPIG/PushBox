"""Bake fixed challenge layouts and replay witnesses. Only authoring uses randomness."""
from collections import Counter, defaultdict, deque
from pathlib import Path
from random import Random
from itertools import groupby
import json
from audit import DIRECTIONS as DIR, read_floors, point

ROOT = Path(__file__).parent


def solve(board, sockets, vault, inspect=False):
    start = next(p for p, t in board.items() if t == "S")
    lights = {p: 1 << i for i, p in enumerate(p for p in board if board[p] in "*123")}
    fuses = {p: 1 << i for i, p in enumerate(p for p in board if board[p] == "x")}
    required = (1 << len(lights)) - 1
    queue = deque()
    parent, choices = {}, {}
    incoming,edges,remaining=defaultdict(list),defaultdict(list),{}
    solution=[]
    for h in range(4):
        state = (start, h, False, 0, 0, 1)
        queue.append(state)
        parent[state] = (None, [f"F{h}", "G"] + ([f"V{h}"] if vault else []))
    while queue:
        state = queue.popleft()
        pos, heading, amber, lit, spent, number = state
        if board[pos] == "E" and lit == required:
            if not solution:
                current=state
                while current is not None:
                    prev, actions=parent[current]
                    solution.append((current,actions))
                    current=prev
                solution.reverse()
                # Four launch orientations are free to fit before departure.
                # Start the witness in its chosen heading, without a dummy refit.
                first, first_actions=solution[1]
                launch=(start,first[1],False,0,0,1)
                solution[0]=(launch,parent[launch][1])
                solution[1]=(first,first_actions[-1:])
            if not inspect: return solution,choices
            remaining[state]=0
            continue
        headings = range(4) if pos == start else (
            (heading, (heading+1)%4) if pos in sockets else (heading,))
        choices[state] = 0
        for h in headings:
            dest = pos+DIR[h]
            jump = dest not in board
            if jump and vault: dest += DIR[h]
            token = board.get(dest)
            if not token or (token=="a" and not amber) or (token=="b" and amber) or spent & fuses.get(dest,0):
                continue
            read = token == str(number)
            nxt = (dest,h,amber ^ (token=="+"),lit | (lights.get(dest,0) if token=="*" or read else 0),
                   spent | fuses.get(dest,0),number+read)
            choices[state] += 1
            if inspect:
                edges[state].append(nxt)
                incoming[nxt].append(state)
            if nxt in parent: continue
            turn = []
            if h != heading:
                turn = ([f"F{h}"] + ([f"V{h}"] if vault else [])) if pos==start else ["Y"]
            parent[nxt] = (state, turn+[("J" if jump else "P")+str(h)])
            queue.append(nxt)
    if not inspect: return [],{}
    queue.extend(remaining)
    while queue:
        state=queue.popleft()
        for prev in incoming[state]:
            if prev not in remaining:
                remaining[prev]=remaining[state]+1
                queue.append(prev)
    decisions=[]
    for (prev,_),(nxt,_) in zip(solution,solution[1:]):
        alternatives=[(s,remaining.get(s)) for s in edges[prev] if s!=nxt]
        decisions.append((prev,nxt,alternatives,remaining[nxt]))
    return solution,decisions


def candidate(base, n, rng):
    # The authored rooms supply the chapter's mission. Build return lanes around
    # its work cells so a pilot can reverse heading by going around a block.
    xs=[int(p.real) for p in base]; ys=[int(p.imag) for p in base]
    width=max(max(xs)+1,4)
    height=max(max(ys)+1,4)
    shift=1+1j
    board={p+shift:t for p,t in base.items()}
    for y in range(height+2):
        for x in range(width+2):
            p=x+y*1j
            if p not in board and rng.random() < (.78 if n<31 else .61): board[p]="."
    old_exit=next(p for p,t in board.items() if t=="E")
    new_exit=rng.choice([p for p,t in board.items() if t=="."])
    board[old_exit],board[new_exit]=".","E"
    sockets={p for p,t in board.items() if t!="S" and rng.random()<.53}
    return board,sockets


def record(n, board, sockets, actions, hint, sealed=False):
    return dict(n=n, cells=[[*point(p),t] for p,t in board.items()],
                sockets=[point(p) for p in sorted(sockets,key=lambda p:(p.imag,p.real))],
                actions=actions,hint=hint,sealed=sealed)


def explain_service(row):
    board={complex(x,y):t for x,y,t in row["cells"]}
    pos=next(p for p,t in board.items() if t=="S")
    lines,events=[],[]
    for i,action in enumerate(row["actions"],1):
        op,h=action[0],int(action[1])
        direction="东北西南"[h]
        if op=="F":
            text=f"在维修位把喷口背向{direction}。先确定离开工位后需要的推力方向。"
        else:
            pos+=DIR[h]*{"I":4,"B":6}.get(op,1)
            text={"R":"把滚筒装到底面并调整轮轴，翻过棱边后滚筒将离地。",
                  "P":"利用目前喷口方向点火。","I":"分两次点火，让普通甲板接住滑行。",
                  "B":"在冰面保留余速时补推，越过减速带再点火。"}[op]
            text+=f"向{direction}落到 {point(pos)}。"
            events.append({"R":"翻入","B":"补推","I":"滑行","P":"平移"}[op])
            token=board[pos]
            if token in "Mx123+*abE": events.append(token if token not in "ab" else "门")
        lines.append(f"{i}. {text}")
    return lines,tuple(k for k,_ in groupby(events))


def service(n, drawing, actions, hint):
    board={x+y*1j:t for y,row in enumerate(drawing.split("/")) for x,t in enumerate(row) if t!="-"}
    return record(n,board,set(),actions.split(),hint,True)


# R is a roll-only contact. In these rooms the gyro is sealed even at the start.
# F aims the jet at a workshop; R installs and engages the roller in its chosen direction.
SERVICE = {
    1: ("S.M/--./--E","F0 P0 P0 F1 P1 P1","到检修台后，亲手改变推进器的安装面。"),
    2: ("S.-/-.-/-M./--E","F1 R0 P1 P1 F1 R0 P1","先翻过弯道，再用侧面喷口推进。在检修台重新安装底面的翻滚器。"),
    3: ("SIIIM/----*/----E","F0 I0 F1 P1 P1","先判断冰上停点，再利用远端检修台去巡灯。"),
    4: ("SIII!.M/------./------E","F0 B0 F1 P1 P1","越带后仍要转弯。把改装留给接收甲板。"),
    10: ("SR-/-.E/-MR","F1 R0 P1 P1 F3 R0 P3","两次滚压之间有一座检修台。第二个弯需要相反方向的推力。"),
}


def roll_course(n, sections, detour):
    # Each leg starts at a bench. A roll trips a contact, then a perpendicular
    # thrust carries the box to the next service bay. Some legs change gate phase
    # or visit ordered relays. Hand-authored intersections keep earlier bays useful.
    board={0j:"S"}
    pos=0j
    actions=[]
    for i,(roll,heading,tiles) in enumerate(sections):
        assert (roll-heading)%2==1
        actions += [f"F{heading}",f"R{roll}"]
        pos+=DIR[roll]
        assert pos not in board
        board[pos]="R"
        for token in tiles:
            pos+=DIR[heading]
            assert pos not in board, (n,pos)
            board[pos]=token
            actions.append(f"P{heading}")
        assert tiles[-1] == ("E" if i==len(sections)-1 else "M")
    for x,y in detour:
        board.setdefault(complex(x,y),".")
    return record(n,board,set(),actions,"回转盘已封印。踏上 R 前，在检修台同时规划轮轴和翻完后的喷口。",True)


ROLLS={
    18: ([(0,1,"+aM"),(0,3,".*E")],[(0,1),(0,2),(2,1)]),
    24: ([(1,0,"xM"),(1,2,"*M"),(1,0,".E")],[(1,0),(3,1),(1,4)]),
    35: ([(0,1,"*M"),(2,1,"+M"),(0,1,"a.E")],[(2,1),(2,2),(-1,3)]),
    46: ([(1,0,"1.M"),(3,0,"2M"),(1,0,"3E")],[(1,0),(3,2),(5,1)]),
    54: ([(2,1,"+aM"),(0,1,"1M"),(2,1,"+b2E")],[(0,2),(1,4),(-2,4)]),
    63: ([(0,1,"x1M"),(0,3,"2M"),(0,1,"*3E")],[(2,2),(3,0),(0,2)]),
    72: ([(1,0,"*M"),(1,2,"x1M"),(1,0,"2.*E")],[(0,2),(1,3),(-2,1)]),
    85: ([(2,3,"b1M"),(2,1,"+aM"),(2,3,"2*3E")],[(-1,-1),(-3,-2),(-4,0)]),
    96: ([(0,1,"+a1M"),(0,3,"x2M"),(0,1,"+b*3E")],[(0,2),(2,3),(3,0)]),
}


def generate():
    base_floors=list(read_floors())
    result=[]
    report=["# 困难航线决策复核","",
            "逐格模型使用当前朝向、已点亮的目标、门色和熔丝状态。在起点可重新装配。其余转座每次进入只允许朝东→北的方向转一次。以下选取喷口与跨隙足共用航向的装配；比较分支时保持该装配，不计坠落复原和手动重开。滚压检修关列出实际回放操作。","",
            "操作记号的数字 0、1、2、3 依次表示东、北、西、南。F 调整推力方向，V 调整跨隙方向，G 把回转盘装到底面。R 在检修位装好滚筒、调整轴向并翻一格。P 点火，J 跨隙，Y 使用转座，I 滑过冰道，B 在冰面补推过带。",""]
    families=Counter()
    coarse=defaultdict(list)
    for n in range(1,101):
        from ratchet_routes import MISSIONS, layout
        if n in MISSIONS:
            row={"n":n}
            row["actions"]=layout(row,True)
            result.append(row)
            continue
        if n in SERVICE or n in ROLLS:
            row=service(n,*SERVICE[n]) if n in SERVICE else roll_course(n,*ROLLS[n])
            result.append(row)
            lines,key=explain_service(row)
            coarse[key].append(n)
            report += [f"### {n:02} 检修航线","",row["hint"],""]+lines+[""]
            continue
        _,_,base,tail=base_floors[n-5]
        rng=Random(7901*n)
        best=None
        for attempt in range(1800):
            board,sockets=candidate(base,n,rng)
            path,choices=solve(board,sockets,n>=31)
            if not path: continue
            actions=[a for _,part in path for a in part]
            forks=sum(choices.get(s,0)>1 for s,_ in path[:-1] if s[0]!=path[0][0][0])
            turns=actions.count("Y")
            if turns<2 or forks<1: continue
            usage=[board[s[0]] for s,_ in path]
            if "a" in base.values() and "a" not in usage: continue
            if "x" in base.values() and "x" not in usage: continue
            if n>=31 and n%3!=0 and not any(a.startswith("J") for a in actions): continue
            events=[]
            for state,part in path[1:]:
                p=state[0]
                if "Y" in part: events.append("转座")
                if part[-1][0]=="J": events.append("跨岸")
                if board[p] in "123*+abx": events.append(board[p])
            signature=tuple(events)
            if families[signature]>=3: continue
            score=min(len(path),35)+min(forks,9)*2+min(turns,7)
            if best is not None and score<=best[0]: continue
            _,details=solve(board,sockets,n>=31,True)
            costly=sum(prev[0]!=path[0][0][0] and any(d is None or d-opt>=2 for _,d in alternatives)
                       for prev,_,alternatives,opt in details)
            if costly<1+n//28: continue
            best=(score,board,sockets,actions,signature,forks,details,costly)
            if score>=20+n//5 and len(path)>5+n//8: break
        if best is None: raise ValueError(f"No navigable yard {n}")
        _,board,sockets,actions,signature,forks,details,costly=best
        families[signature]+=1
        if n==31:
            # Teach the new foot with an isolated landing, including for players who
            # reach the last workshop by a shortcut through the turning yard.
            end=next(p for p,t in board.items() if t=="E")
            h=next(h for h,d in enumerate(DIR) if end+d not in board and end+2*d not in board
                   and all(end+2*d+side not in board for side in DIR))
            board[end]="M"
            board[end+2*DIR[h]]="E"
            actions.extend([f"F{h}",f"V{h}",f"J{h}"])
        # Preserve the braking final on the last floor. An isolated workshop allows
        # the player to set the runway heading independently of the arrival pose.
        if n==100:
            direction=None
            for d in DIR:
                end=next(p for p,t in board.items() if t=="E")
                if all(end+i*d not in board for i in range(1,7)):
                    direction=d
                    break
            if direction is not None:
                h=DIR.index(direction)
                board[end]="M"
                for i,t in enumerate("III!.E",1): board[end+i*direction]=t
                actions.extend([f"F{h}",f"B{h}"])
        row=record(n,board,sockets,actions,"@ 转座每次停靠只转一次。先找回程，再决定在哪个路口转弯。")
        if n==31: row["hint"]="出口独立在远岸。在末端检修台装好跨隙足，越过最后的断口。"
        row["forks"]=forks
        row["critical"]=costly
        report += [f"### {n:02}　{base_floors[n-5][0]}","",
                   f"示范路线有 {costly} 次起点之外的取舍，替代走法会断路或至少多走两格。",""]
        for i,(prev,nxt,alts,opt) in enumerate(details,1):
            heading="东北西南"[nxt[1]]
            delta=abs(nxt[0]-prev[0])
            verb=("重新定向" if prev[0]==details[0][0][0] else "使用转座") if prev[1]!=nxt[1] else "保持航向"
            line=f"{i}. 在 {point(prev[0])} {verb}，向{heading}{'跨隙' if delta==2 else '推进'}至 {point(nxt[0])}。"
            for other,d in alts:
                diff="无法从该状态完成" if d is None else f"至少多走 {d-opt} 格" if d>opt else "同样可达"
                line+=f" 改向{'东北西南'[other[1]]}会{diff}。"
            report.append(line)
        key=[]
        for prev,nxt,alts,opt in details:
            if prev[0]!=details[0][0][0] and any(d is None or d-opt>=2 for _,d in alts):
                key.append("提前转弯" if prev[1]!=nxt[1] else "保留航向")
            if abs(nxt[0]-prev[0])==2: key.append("跨岸")
            if nxt[3]!=prev[3]: key.append("点灯" if board[nxt[0]]=="*" else "登记")
            if nxt[2]!=prev[2]: key.append("切相")
            if nxt[4]!=prev[4]: key.append("封路")
        coarse[tuple(k for k,_ in groupby(key))].append(n)
        report+=[""," ".join(actions),""]
        result.append(row)
    largest=max(map(len,coarse.values()))
    assert largest<=3,[ids for ids in coarse.values() if len(ids)>3]
    report[6:6]=[f"100 条示范路线中，将方向、坐标和连续同类动作合并后，同类决策序列最多出现 {largest} 关。转座关仅在替代走法断路或多走至少两格时计入转弯取舍。",""]
    return result


if __name__=="__main__":
    rows=generate()
    from arrival_routes import write_routes
    write_routes(rows,True)
    print("Solved",len(rows),"yards")
