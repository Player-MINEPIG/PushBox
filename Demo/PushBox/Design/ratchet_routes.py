"""Author early missions and find real-input routes under the single-turn rule."""
from heapq import heappop, heappush
from itertools import count

D = (1, 1j, -1, -1j)

# South to north. Each drawing has its own geometry and actual input witness.
MISSIONS = {
    6: ("借站返航", [
        ("SE.*M", "", "F0 P0 P0 P0 P0 F2 P2 P2 P2",
         "电梯停在信标前面。驶过它以后，哪里还能改变返航方向？"),
        ("SE.*M/----./----*/----M", "", "F0 P0 P0 P0 P0 F1 P1 P1 P1 F3 P3 P3 P3 F2 P2 P2 P2",
         "先借道灰色电梯。远端有第二盏灯，两段返程需要不同的推力方向。")]),
    7: ("横移过缝", [
        ("S.--/-*E-", "", "F0 L1 P0 R1 P0",
         "两段直道错开了一格。离开起点后，喷口与滚筒的安装方向就固定了。"),
        ("S.---/-*M--/--*.E", "", "F0 L1 P0 R1 P0 F0 L1 R1 P0 P0",
         "两次错层之间只有一个工位。第一次翻身后滚筒会离地，在中继站重新找底面。")]),
    8: ("余速切线", [
        ("SIII!.*/------./------E", "6,0", "F0 G B0 Y P1 P1",
         "橙带后面是一处直角弯。哪一段需要保留速度，哪一格需要停稳？"),
        ("SIII!.*/------./----E..", "6,0 6,2", "F0 G B0 Y P1 P1 Y P2 P2",
         "穿过橙带后连续两处弯道各给一次转向。第一次靠站前就看好第二处转座。")]),
    9: ("熔丝留路", [
        ("M*Sx.*E", "", "F2 P2 P2 F0 P0 P0 P0 P0 P0 P0",
         "起点两侧各有一盏灯。红桥只能进入一次，跨过去之前先确认身后还有没有暗灯。"),
        ("M*Sx.M/-----*/---EM.", "5,1 5,2", "F2 G P2 P2 F0 P0 P0 P0 P0 P0 F1 P1 P1 Y P2 F2 P2",
         "跨单程熔丝前先清掉近岸信标。远岸的转座只能转一次，预留进港方向。")]),
    10: ("双相归港", [
        ("S.b*.M/-+----/-a----/-*----/-E----", "0,0 1,0",
         "F0 G P0 P0 P0 P0 P0 F2 P2 P2 P2 P2 P2 F0 P0 Y P1 P1 P1 P1",
         "两扇门共用一组电源。踩下换相台时，哪一盏灯的通路会关闭？"),
        ("S.b*.M/-+----/-a----/-*----/-+----/-b----/-E----", "0,0 1,0",
         "F0 G P0 P0 P0 P0 P0 F2 P2 P2 P2 P2 P2 F0 P0 Y P1 P1 P1 P1 P1 P1",
         "取回蓝舱信标后再换相。第二盏灯之后还有一道蓝门，找出恢复蓝相的时机。")])
}

def layout(row, hard):
    title, variants = MISSIONS[row["n"]]
    drawing, marks, route, hint = variants[int(hard)]
    cells = [[x,y,t] for y,line in enumerate(drawing.split("/"))
             for x,t in enumerate(line.strip()) if t != "-"]
    row.update(title=title,hint=hint,cells=cells,sockets=[list(map(int,p.split(","))) for p in marks.split()])
    if hard:
        row["sealed"] = row["n"] == 7
        for key in ("critical","forks"): row.pop(key,None)
    return route.split()

def reaches_exit(board, actions):
    p = next(p for p,t in board.items() if t=="S")
    stars = {p for p,t in board.items() if t=="*"}
    for action in actions:
        if action[0] in "PRJIB":
            p += D[int(action[1])] * {"J":2,"I":4,"B":6}.get(action[0],1)
            if p not in board: return False
            stars.discard(p)
            if board[p]=="E" and not stars: return True
    return False

def search(board, sockets, vault, repair):
    start = next(p for p,t in board.items() if t=="S")
    bits = {p:1<<i for i,p in enumerate(p for p,t in board.items() if t=="*")}
    fuse = {p:1<<i for i,p in enumerate(p for p,t in board.items() if t=="x")}
    spurs = {p+d for p,t in board.items() if t not in "I!" for d in D if p+d not in board} if repair else set()
    if vault:
        spurs = {p for p in spurs if not any(p+d in board and p-d in board for d in D)}
    required = sum(bits.values())
    seq=count()
    queue=[]
    parent={}
    best={}
    initial=(start,-1,False,0,0)
    heappush(queue,(0,next(seq),initial))
    best[initial]=0
    while queue:
        cost,_,s=heappop(queue)
        if best[s]!=cost: continue
        p,heading,amber,lit,spent=s
        tile=board.get(p,"M")
        if tile=="E" and lit==required:
            steps=[]
            while s!=initial:
                s,actions,edits=parent[s]
                steps.append((actions,edits))
            steps.reverse()
            return [a for part,_ in steps for a in part], {e for _,part in steps for e in part}
        for h,d in enumerate(D):
            edits=[]
            acts=[]
            if h!=heading:
                if tile in "SM" or (repair and tile=="." and (h!=(heading+1)%4 or p not in sockets)):
                    if tile==".": edits.append((p,"M"))
                    acts=[f"F{h}"]+([f"V{h}"] if vault else [])
                    if heading==-1: acts+=["G"]
                elif h==(heading+1)%4 and (p in sockets or repair):
                    acts=["Y"]
                    if p not in sockets: edits.append((p,"@"))
                else: continue
            q=p+d
            variants=[]
            if board.get(q)=="I":
                strip="".join(board.get(p+i*d,"-") for i in range(1,7))
                if strip.startswith("III!."): variants=[(p+6*d,"B")]
                elif strip.startswith("III"): variants=[(p+4*d,"I")]
            elif q in board: variants=[(q,"P")]
            else:
                if vault and q+d in board: variants.append((q+d,"J"))
                if q in spurs and p in board: variants.append((q,"P"))
            for q,op in variants:
                target=board.get(q)
                more=list(edits)
                if target is None:
                    if q not in spurs: continue
                    more.append((q,"M"))
                if target in ("!","I") or target=="a" and not amber or target=="b" and amber or spent & fuse.get(q,0): continue
                nxt=(q,h,amber^(target=="+"),lit|bits.get(q,0),spent|fuse.get(q,0))
                penalty=sum(100 if t=="@" else 300 if pt in board else 700 for pt,t in more)
                distance=cost+penalty+len(acts)+1
                if distance>=best.get(nxt,float("inf")): continue
                best[nxt]=distance
                parent[nxt]=(s,acts+[op+str(h)],more)
                heappush(queue,(distance,next(seq),nxt))
    return None

def prepare(row, hard):
    board={complex(x,y):t for x,y,t in row["cells"]}
    sockets={complex(x,y) for x,y in row.get("sockets",[])}
    field="actions" if hard else "moves"
    if row["n"] in MISSIONS:
        actions=layout(row,hard)
    elif (hard or any(a.startswith("F") for a in row[field])) and reaches_exit(board,row[field]):
        return
    else:
        solution=search(board,sockets,row["n"]>=31,False)
        if not solution:
            solution=search(board,sockets,row["n"]>=31,True)
            if not solution: raise ValueError(("no route",hard,row["n"]))
            for p,t in sorted(solution[1],key=lambda e:(e[0].imag,e[0].real,e[1])):
                if t=="@": sockets.add(p)
                else: board[p]=t
            solution=search(board,sockets,row["n"]>=31,False)
            if not solution: raise ValueError(("repair failed",hard,row["n"]))
            row["cells"]=[[int(p.real),int(p.imag),t] for p,t in board.items()]
            row["sockets"]=[[int(p.real),int(p.imag)] for p in sorted(sockets,key=lambda p:(p.imag,p.real))]
        actions=solution[0]
    row[field]=actions
    if not reaches_exit({complex(x,y):t for x,y,t in row["cells"]},actions):
        raise ValueError(("bad authored route",hard,row["n"]))
