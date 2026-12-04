"""Find bypasses, including non-witness loadouts, before baking a pair."""
from collections import deque
from itertools import product
import json
from paired_course import generate, LESSONS, ROOT, ROLLER_FLOOR, GYRO_FLOOR, VAULT_FLOOR, MAGNET_FLOOR

D = (1,1j,-1,-1j)
# A pass must contain these ordered events, with arbitrary moves in between.
# d = dark lift, U = roll carrying an upward foot, H = transverse roll,
# V = transverse jump, c = pivot on a previously used socket.
CHECKS = [
    ("PP","MS"), ("III","gb*+a"), ("!","g!b"), ("PR","*H*"),
    ("*S","b*b+"), ("IIIR","IIIH*P"), ("Y","Y**Yc"), ("IIIRY","bM+IIIRYb"),
    ("*x*","H*YYx*"), ("b*+a*","b*YY+a*"),
    ("g","+Ya*aga"), ("xM+MxYa","xbM+Mx*Ya"), ("M*Mc","Mb*MbHc"),
    ("RYY","+HYa*+Yb"), ("Tr","bHbMTr"), ("IH!","IHYIII!Yb"),
    ("J","JYJ*YJ"), ("J*J","bV+YY*Ja"), ("PVxP","Y*VxP"), ("Q","JYQ"),
    ("QC~~B","QCQ~~B"), ("UJQ","UYJQ"), ("J*+Q*","+Ja*+bQ*"),
    ("*J+a*!Y","*V+a*!Y"), ("Jx*YQJx","UHJx*YQJx"),
]


def tip(axis, direction):
    if axis==4: return direction
    if axis==5: return (direction+2)%4
    if axis==direction: return 5
    if axis==(direction+2)%4: return 4
    return axis


def turn(axis):
    return (axis+1)%4 if 0<=axis<4 else axis


def progress(pattern, matched, events):
    for event in events:
        if matched<len(pattern) and event==pattern[matched]:
            matched+=1
    return matched


def graph(n, plan, *, allow_glide=True):
    tiles={complex(x,y):t for x,y,t in plan["cells"]}
    seats={complex(x,y) for x,y in plan["sockets"]}
    span=max(abs(a-b) for a in tiles for b in tiles)
    start=next(p for p,t in tiles.items() if t=="S")
    dark=frozenset(p for p,t in tiles.items() if t=="*")
    # Deliberately allow more freedom than the game. Ignore mount conflicts,
    # allow a gyro after any roll and allow braking on every ice square.
    feet=range(6) if n>=VAULT_FLOOR else [-1]
    bases=range(5) if n>=ROLLER_FLOOR else [4]
    fits=list(product(range(6),feet,bases,range(6) if n>=MAGNET_FLOOR else [-1]))
    initial=(start,False,dark,frozenset(),None,frozenset())
    queue=deque([initial])
    edges={initial:[]}
    wins=set()
    while queue:
        state=queue.popleft()
        p,amber,dark,spent,mount,turned=state
        if tiles[p]=="E" and not dark:
            wins.add(state)
            continue
        for jet,foot,base,magnet in fits if mount is None else [mount]:
            poses=[(jet,foot,magnet,"")]
            if n>=GYRO_FLOOR and (p in seats or tiles[p]=="C") and base==4:
                rotate=(lambda v: turn(turn(turn(v)))) if tiles[p]=="C" else turn
                poses.append((rotate(jet),rotate(foot),rotate(magnet),"Yc" if p in turned else "Y"))
            for push,jump,pull,prefix in poses:
                moves=[]
                if 0<=pull<4 and p+D[pull] not in tiles:
                    q=p+2*D[pull]
                    while q not in tiles and abs(q-p)<=span: q+=D[pull]
                    if tiles.get(q)=="A": moves.append((q,(push,jump,base,pull),"Q"))
                if push<4:
                    moves.append((p+D[push],(push,jump,base,pull),"P"))
                if 0<=jump<4 and p+D[jump] not in tiles:
                    moves.append((p+2*D[jump],(push,jump,base,pull),"JV" if push<4 and (push-jump)%2 else "J"))
                if base<4 and push!=4 and tiles.get(p+D[base])!="!":
                    roll=("T" if push==5 else "")+"R"+("U" if foot==4 else "")+("H" if push<4 and (push-base)%2 else "")
                    moves.append((p+D[base],(tip(push,base),tip(jump,base),4,tip(pull,base)),roll))
                for q,gear,verb in moves:
                    t=tiles.get(q)
                    if not t or q in spent or t=="a" and not amber or t=="b" and amber: continue
                    event="d" if t=="E" and dark else t
                    if t=="r": event="r" if verb.startswith(("R","T")) else "p"
                    if t=="*" and q not in dark:
                        event="."
                    # Include gliding straight through a light or switch without docking.
                    for trigger in ([event,"."] if allow_glide and event in "*+" and verb=="P" else [event]):
                        label="g" if event=="+" and trigger=="." else trigger
                        nxt=(q,amber^(trigger in "+r"),dark-{q} if trigger=="*" else dark,
                             spent|{q} if t=="x" else spent,None if t in "SM" else gear,
                             turned|{p} if prefix else turned)
                        if nxt not in edges:
                            edges[nxt]=[]
                            queue.append(nxt)
                        edges[state].append((prefix+verb+label,nxt))
    assert wins, (n,"no win")
    return initial,edges,wins


def bypass(model,pattern):
    initial,edges,wins=model
    queue=deque([(initial,0,"")])
    least={initial:0}
    while queue:
        state,matched,path=queue.popleft()
        if state in wins: return path
        for events,nxt in edges[state]:
            done=progress(pattern,matched,events)
            if done>=least.get(nxt,len(pattern)): continue
            least[nxt]=done
            queue.append((nxt,done,path+" "+events))
    return None


# These decks have no ice or boost. A pulse stops before the next cooldown,
# so every visit docks. Also run the more permissive search below.
DOCKED = {
    (12,"normal"): ("*xbM+MxYa","HRH"),
    (12,"hard"): ("xbM+Mx*Ya","HRH"),
    (13,"normal"): ("+YaxM*MH*+cb",),
    (13,"hard"): ("+aMHa+Yb*MbH+ca",),
    (15,"normal"): ("TrSar*pbY",),
    (15,"hard"): ("bHp*bMTrMYa",),
}


# Each prefix must be playable yet leave no winning continuation, even
# allowing any matching equipment. Use settled moves on these plain decks.
TRAPS = {
    7: "P. P. P. P* PC YP. PC YP. P. Pd",  # shortcut reaches a dark lift
    9: "P. Px",                           # spent the only return bridge
    14: "P. PC RH+",                      # early roll closes the adjacent blue gate
    18: "Pb JVx P. P+ P. YP. P. YP. P* JV.",  # jump one lane too soon
}


def check_trap(n,plan):
    start,edges,wins = graph(n,plan,allow_glide=False)
    states = {start}
    for event in TRAPS[n].split():
        states = {dst for src in states for label,dst in edges[src] if label==event}
        assert states,(n,"unreachable mistake",event)
    queue = deque(states)
    while queue:
        src = queue.popleft()
        assert src not in wins,(n,"mistake has a recovery")
        for _,dst in edges[src]:
            if dst not in states:
                states.add(dst)
                queue.append(dst)


def verify(rows):
    profiles={}
    patterns=sorted({p for pair in CHECKS for p in pair})
    results=[]
    for row,(base,extra) in zip(rows[:len(CHECKS)],CHECKS,strict=True):
        n=row["n"]
        if n in TRAPS: check_trap(n,row["hard"])
        normal=set()
        sizes=[]
        for mode in ("normal","hard"):
            if (n,mode) in DOCKED:
                assert not any(t in "I!~" for _,_,t in row[mode]["cells"])
                docked=graph(n,row[mode],allow_glide=False)
                for pattern in DOCKED[n,mode]:
                    shortcut=bypass(docked,pattern)
                    if shortcut is not None:
                        raise ValueError((n,mode,"docking bypass",pattern,shortcut))
            model=graph(n,row[mode])
            sizes.append(len(model[1]))
            required={p for p in patterns if bypass(model,p) is None}
            criteria={base,extra} if mode=="hard" else {base}
            criteria.update(LESSONS[n-1][1])
            if n==25 and mode=="hard": criteria.update("PRYJQ")
            if n==11: criteria.update(("+","*","g", "g*+Y" if mode=="normal" else "+*g"))
            for requirement in criteria:
                path=bypass(model,requirement)
                if path is not None:
                    raise ValueError((n,mode,"bypass",requirement,path))
            if mode=="normal":
                normal=required
            elif extra in normal:
                raise ValueError((n,"hard decision already mandatory in normal",extra))
            key=frozenset(required)
            if key in profiles:
                raise ValueError(("same mandatory events",profiles[key],n,mode))
            profiles[key]=(n,mode)
        results.append((base,extra,*sizes))
    return results


if __name__=="__main__":
    rows=generate()
    results=verify(rows)
    assert rows==json.loads((ROOT/"Course.json").read_text(encoding="utf8"))
    from export_boards import export
    export(rows,check=True)
    print(len(results),"planar pairs searched,",len(rows)-len(results),"vertical pairs exported for UE replay")
