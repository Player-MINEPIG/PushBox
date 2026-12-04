"""Regenerate the player-facing audit from the same inputs used by UE replay."""
from collections import deque
import json
from check_course import D, ROOT, verify

DOCS=ROOT.parents[2]/"Docs"
NAMES="东北西南"
EVENTS={"r":"翻入换相","p":"平移经过滚压换相台","Q":"磁引","C":"顺时针转座","~":"速滑","B":"制动","T":"顶面喷口翻到侧面","g":"滑过换相台而不停","P":"推进","R":"翻滚","Y":"回转","J":"跨隙","I":"冰道","!":"越带",
        "*":"点灯","+":"换相","a":"琥珀门","b":"蓝门","x":"熔丝","M":"工位",
        "S":"起点","d":"借道电梯","H":"横滚保留侧推","U":"顶面脚掌随翻滚转向",
        "V":"横跨后保留侧推","c":"重访同一转座再转"}
MISTAKES=[
    "把喷口装在目标一侧会向反方向走。先根据尾焰反推移动方向。",
    "第一格冰会从脚下滑过。用实际停点校准下一次点火。",
    "若等到完全停稳才补推，橙带会把箱子弹回。观察冷却结束时还剩多少速度。",
    "普通关过早翻滚会掉出直道。困难关即使有落点，也要检查是否会漏灯。",
    "死巷里没有掉头位置。把去程和回程分别交给两个组件，或把顶面喷口翻到侧面。",
    "冰面上不能直接使用回转盘。让减速带把箱子弹回最后一格冰，再靠接触面翻出去。",
    "直走也能绕到电梯，但北侧灯还暗着。倒推最后一次转向，发现中央转座要从两个方向各用一次。",
    "关门弹回能精确停在冰缘。从冰上翻到旁边的转座，再绕到同一扇门的另一侧。",
    "看到上排的灯再翻已经太晚。脚下的熔丝也是下排返程唯一的桥，必须在它前一格换道。",
    "先踩加号会关掉蓝门，把尚未访问的灯隔在门后。",
    "去程停稳会立即关闭蓝门。利用冰面余速滑过开关，回程从普通地面单推，正好停在开关上。",
    "两座桥起初都能走。先看出口门色，再找换相后仍能通过的桥。普通版要在去程取灯，困难版要在回程点灯后才换道。",
    "每次停在中心都会换相。普通版要从不同方向两次转入，困难版要先直穿，再两次从东面进入。每次离开工位前，先确定当前门色允许在哪一侧翻滚。",
    "在中央转座提前翻上加号会关掉旁边的蓝门。先在下排换相，翻身后沿外圈回来，第二次经过中央转座时底面才有盘。",
    "同一块 R+ 可以走过，也可以翻入。死巷强制翻进去再推回来，喷口必须从顶面翻到侧面。双排路段则要从下一扇门的颜色倒推在哪一格翻滚。",
    "普通关第一段太早补推会滑过最佳换道点，太晚则够不到第二条冰道。第二段反而必须尽早补推。困难关改变目标停点，还要保住蓝相并让回转盘贴地。实机回放以每秒 120 步测试，从第一次点火开始计时。第 132–171 步补推停在第六格，第 92–131 步补推停在第七格，各有 40 个连续时点。真人可用冰格位置与减速幅度判断。",
    "脚掌指向落点，喷口朝移动方向的背面。两种组件的安装方向不同。",
    "远岸没有工位。换相后原来的蓝门关闭，去程落点也已熔断。先找琥珀门正上方的起跳格，再反推两次回转后的脚掌和推力。",
    "横跳后要继续沿岸推进。普通版先跳后转，困难版先转后跳，出发前要把两个方向一起推演。",
    "脚掌只能跨一格空隙。沿安装方向找第一块地板，确认它带有 U 标记。",
    "先看落岸后要向哪里推进。困难版要同时推演两个安装面顺时针转过九十度后的朝向。",
    "脚掌如果出发时就朝着断口，翻完会朝下。先从起跳姿态倒推一次翻身。",
    "先从需要往返的短断口取灯。长断口的磁锚只有站在门上才能吸到，必须保留正确门色。",
    "离开最后工位后还要越带和转弯。跨熔丝之前先处理近岸灯。",
    "先从返程熔丝倒推脚掌朝向。困难版还要在出发前分配五个安装面，横滚和回转都会改变后续方向。"
]


def read(name):
    return json.loads((ROOT/name).read_text(encoding="utf8"))


def board(plan):
    tiles={complex(x,y):t for x,y,t in plan["cells"]}
    return tiles,next(p for p,t in tiles.items() if t=="S")


def route(plan):
    tiles,pos=board(plan)
    dark={p for p,t in tiles.items() if t=="*"}
    amber=False
    trace=[]
    steps=[]
    for action in plan.get("actions",plan.get("moves")):
        if action in ("Coast6","Coast7","Rush4"):
            pos+=int(action[-1])
            assert pos in tiles
            steps.append({"Coast6":"向东点火，约 1.25 秒后补推，等箱体在第六格冰上停稳",
                          "Coast7":"向东点火，约 0.90 秒后补推，等箱体在第七格冰上停稳",
                          "Rush4":"横滚后向东点火，约 0.83 秒后补推，越过减速带落在接收格"}[action])
            continue
        op=action[0]
        h=int(action[1]) if len(action)>1 else 0
        direction=NAMES[h]
        setup={"A":f"磁引器朝{direction}","T":"把喷口装在顶面","F":f"把喷口装在{NAMES[(h+2)%4]}面，准备向{direction}推进","G":"回转盘装到底面",
               "N":f"回转盘预装在{direction}面","L":f"滚筒装到底面，箭头朝{direction}",
               "U":"跨隙足预装在顶面","V":f"跨隙足朝{direction}","Y":"在转座顺时针转九十度" if tiles[pos]=="C" else "在转座逆时针转九十度"}
        if op in setup:
            steps.append(setup[op])
            continue
        distance={"Q":4,"W":3,"Z":2,"K":3,"D":4,"J":2,"I":4,"B":6}.get(op,1)
        if op=="J": trace.append("J")
        for i in range(1,distance+1):
            t=tiles.get(pos+D[h]*i)
            if t in ("I","!","+","a","b","x"): trace.append(t)
        pos+=D[h]*distance
        t=tiles[pos]
        verb={"Q":"磁引","W":"滑到制动台","Z":"沿冰面滑行","K":"分两次点火，借阻挡弹回","D":"在冰上补推滑过开关","P":"推进","R":"翻滚","J":"跨隙","I":"分两次点火滑行","B":"滑行中补推越带，再推进"}[op]
        note=""
        if t=="*":
            if pos in dark: trace.append("*")
            dark.discard(pos)
            note=f"，剩余 {len(dark)} 盏暗灯"
        if t=="r" and op!="R": note="，平移不换相"
        if t=="+" or (t=="r" and op=="R"):
            amber=not amber
            note="，切到琥珀相" if amber else "，切到蓝相"
        if t=="x": note="，这格已熔断"
        if t=="E": note="，灰色电梯可借道" if dark else "，离站"
        steps.append(f"向{direction}{verb}到 ({int(pos.real)}, {int(pos.imag)}){note}")
        if t=="E" and not dark: break
    assert tiles[pos]=="E" and not dark
    return trace,steps


def possible_without(plan,vault,skip):
    # Give the pilot free steering. Failure even here proves a geometric bottleneck.
    tiles,start=board(plan)
    initial=(start,False,frozenset(p for p,t in tiles.items() if t=="*"),frozenset())
    queue=deque([initial])
    seen={initial}
    while queue:
        p,amber,dark,spent=queue.popleft()
        if tiles[p]=="E" and not dark: return True
        for d in D:
            q=p+d
            if q not in tiles and vault and skip!="J": q+=d
            t=tiles.get(q)
            if not t or t==skip or q in spent or t=="a" and not amber or t=="b" and amber: continue
            for phase in ([False,True] if t=="+" else [amber]):
                nxt=(q,phase,dark-{q},spent|{q} if t=="x" else spent)
                if nxt not in seen:
                    seen.add(nxt)
                    queue.append(nxt)
    return False


def describe(pattern):
    return " → ".join(EVENTS[p] for p in pattern) or "无"


def previous(rows):
    normal=[r["normal"] for r in [rows[0],rows[3],rows[1],rows[2]]]+read("FlightPlans.json")
    lines=[]
    lost=0
    for n,(a,b) in enumerate(zip(normal,read("HardPlans.json"),strict=True),1):
        first,_=route(a)
        second,_=route(b)
        missing=[t for t in "I!+abxJ" if t in first and t not in second and not possible_without(a,n>=31,t)]
        missing+=["*"]*max(0,first.count("*")-second.count("*"))
        lost+=bool(missing)
        lines.append(f"| {n} | {describe(first)} | {describe(second)} | {describe(missing) if missing else '—'} |")
    return [f"旧版 100 对中，至少 {lost} 对可以用原困难回放绕过普通关的必要地形或减少必点信标。下表记录两条实际回放经过的关键地形。普通关允许自由转向，移除某种地形后仍无路可走，才把它列为必要。横线表示这项检查没有找到遗漏。编号登记和滚压触点可选做。",
            "","| 旧层 | 普通示范 | 困难示范 | 已证实可省略 |","|---|---|---|---|",*lines]


def main():
    rows=read("Course.json")
    results=verify(rows)
    lines=["# 配对战役考点复核","","[困难关设计准则、试玩反馈和逐对差异](困难关设计与验收.md)","",
           "前五章逐步列出操作，第六章单列立体动作的时机。普通通关开放下一普通关和本关困难版。全解锁可随时关闭，通关记录单独保存。第 3、6、16、19 关离站时分别发放翻滚器、回转盘、跨隙足和磁引器，下一关亲手装配。","",
           "| 组件 | 初次独立使用 | 地形练习 | 综合运用 |","|---|---|---|---|",
           "| 推进器 | 1 反推 | 2 冰面、3 减速带 | 4 配合翻滚 |",
           "| 翻滚器 | 4 拐角 | 5 信标死巷、6 冰缘 | 8 翻面接转座 |",
           "| 回转盘 | 7 转向 | 8 门与转座、9 熔丝、10 双相门 | 11–15 速度、重访和预装 |",
           "| 跨隙足 | 17 短跳 | 18 信标往返、19 熔丝横跳 | 22 翻面起跳 |",
           "| 磁引器 | 20 隔空吸附 | 21 反转座与制动、22 翻面、23 相门 | 25 两种距离与五面装配 |","",
           "前五章逐关从起点枚举装配、转向、翻滚、跳跃、门色、熔丝和信标状态。对同一组动作顺序逐项寻找能省略它的通关路线。每张图得到一组无法省略的顺序。50 组互不相同。每个困难关保留指定的普通核心考点，并要求一项普通关可省略的操作顺序。下表摘录每关的主要判断。","",
           "第 12、13、15 关还会单独检查普通甲板上停稳时的换相顺序。第 7、9、14、18 困难关还检查错误路线能否补救。第 16 关的补推时机由引擎按固定物理步长实测。通用模型允许冰面逐格刹停、滑过开关与信标、翻滚后使用回转盘，也放宽了同面安装冲突。它检查格点路线。连续速度、冷却和动画交给游戏回放验证。下面的思考过程是设计推演，玩家还可能找到别的操作方式。","",
           "| 层 | 两种模式共同考点 | 困难关的关键变化 |","|---|---|---|"]
    for r in rows:
        lines.append(f'| {r["n"]:02} {r["title"]} | {r["focus"]} | {r["extra"]} |')
    for r,(base,extra,ns,hs),mistake in zip(rows[:len(results)],results,MISTAKES,strict=True):
        lines+=["",f'## {r["n"]:02}　{r["title"]}',"",mistake,"",
                f"两图共同的必要操作包括 {describe(base)}。困难版还要求 {describe(extra)}。枚举状态数分别为 {ns}、{hs}。"]
        for mode,label in (("normal","普通"),("hard","困难")):
            _,steps=route(r[mode])
            lines+=["",f"### {label}操作推演",""]+[f"{i}. {s}。" for i,s in enumerate(steps,1)]
    lines+=["","## 立体航道","",
            "第 25 关获得第二只推进器。第 26 至 30 关保留全部六件，攻略只列出示例路线需要的安装面。格点搜索只覆盖前 25 对，立体关用 UE 按 120 Hz 回放，检查落点高度和通关。"]
    for r in rows[len(results):]:
        lines+=["",f'### {r["n"]} {r["title"]}',"",r["focus"],"",r["extra"]]
    lines+=["","## 旧版逐关复核","",*previous(rows)]
    (DOCS/"配对战役考点复核.md").write_text("\n".join(lines)+"\n",encoding="utf8")


if __name__=="__main__":
    main()
