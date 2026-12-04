"""Solve the authored docking puzzles, export real-input replays and a Chinese decision log."""
from collections import Counter, defaultdict, deque
from pathlib import Path
import json
import sys
from itertools import groupby

ROOT = Path(__file__).resolve().parent
PROJECT = ROOT.parent
DIRECTIONS = (1, 1j, -1, -1j)
HEADINGS = "东北西南"
CHAPTERS = ("识面与靠站", "双色供电", "一次性通道", "隔岸着陆", "按序登记",
            "回路调度", "熔丝与回程", "群岛航行", "交叉巡检", "轨道总检")


def read_floors():
    for line in (ROOT / "Floors.txt").read_text(encoding="utf8").splitlines():
        if not line.strip() or line.startswith("#"):
            continue
        if line.startswith("@mission "):
            from ratchet_routes import MISSIONS
            n=int(line.split()[1])
            title, variants=MISSIONS[n]
            drawing, _, _, hint=variants[0]
            yield title,hint,{x+y*1j:t for y,r in enumerate(drawing.split("/")) for x,t in enumerate(r) if t!="-"},""
            continue
        title, hint, drawing = line.strip().split("|")
        tail = "boost" if "^" in drawing else "ice" if "~" in drawing else ""
        rows = drawing.replace("^", "").replace("~", "").split("/")
        board = {x + y * 1j: tile for y, row in enumerate(rows)
                 for x, tile in enumerate(row) if tile != "-"}
        assert set(board.values()) <= set("S.E*x+ab123")
        assert all(list(board.values()).count(k) == 1 for k in "SE")
        yield title, hint, board, tail


def destinations(board, pos, vault):
    for direction in DIRECTIONS:
        target = pos + direction
        if target in board:
            yield target, False
        elif vault and target + direction in board:
            yield target + direction, True


def solve(board, vault):
    start = next(p for p in board if board[p] == "S")
    goals = {p: 1 << i for i, p in enumerate(p for p in board if board[p] in "*123")}
    fuses = {p: 1 << i for i, p in enumerate(p for p in board if board[p] == "x")}
    initial = (start, False, 0, 0, 1)
    queue = deque([initial])
    reached = {initial}
    outgoing, incoming = defaultdict(list), defaultdict(list)
    distance = {}
    while queue:
        state = queue.popleft()
        pos, amber, lit, spent, number = state
        if board[pos] == "E" and lit == (1 << len(goals)) - 1:
            distance[state] = 0
            continue
        for target, _ in destinations(board, pos, vault):
            tile = board[target]
            if (tile == "a" and not amber) or (tile == "b" and amber) or (spent & fuses.get(target, 0)):
                continue
            reads = tile == str(number)
            lights = reads or tile == "*"
            new = (target, amber ^ (tile == "+"), lit | (goals.get(target, 0) if lights else 0),
                   spent | fuses.get(target, 0), number + reads)
            outgoing[state].append(new)
            incoming[new].append(state)
            if new not in reached:
                reached.add(new)
                queue.append(new)
    queue.extend(distance)
    while queue:
        state = queue.popleft()
        for prev in incoming[state]:
            if prev not in distance:
                distance[prev] = distance[state] + 1
                queue.append(prev)
    if initial not in distance:
        return [], outgoing, distance
    path = [initial]
    while distance[path[-1]]:
        path.append(next(t for t in outgoing[path[-1]] if distance.get(t) == distance[path[-1]]-1))
    return path, outgoing, distance


def add_runway(board, mode):
    origin = next(p for p in board if board[p] == "E")
    if not mode:
        return 0
    strip = "III!.E" if mode == "boost" else "IIIE"
    for direction in DIRECTIONS:
        cells = [origin + (i + 1) * direction for i in range(len(strip))]
        if any(p in board for p in cells):
            continue
        # An isolated approach keeps the player from entering the runway sideways.
        if any(p + side in board for p in cells for side in (direction*1j, -direction*1j)):
            continue
        board[origin] = "M"
        board.update(zip(cells, strip))
        return direction
    raise ValueError("跑道需要外沿出口")


def point(p):
    return [int(p.real), int(p.imag)]


def coord(p):
    return "(%d,%d)" % tuple(point(p))


def strategy_families(board, initial, edges, remaining, tail):
    # Distance decreases on every edge of the shortest-path DAG. Visit every tie.
    families, routes = set(), 0
    pending = [(initial, ())]
    while pending:
        state, prefix = pending.pop()
        if not remaining[state]:
            routes += 1
            events = list(prefix)
            if tail: events.append("余速补推" if tail == "boost" else "冰上滑行")
            families.add(tuple(k for k, _ in groupby(events)) or ("原地转向",))
            continue
        for nxt in edges[state]:
            if remaining.get(nxt) != remaining[state]-1:
                continue
            tile = board[nxt[0]]
            events = []
            if abs(nxt[0]-state[0]) == 2: events.append("跨岸")
            if tile == "+": events.append("换相")
            if tile in "ab": events.append("过门")
            if tile == "x": events.append("熔断")
            if nxt[2] != state[2]: events.append("信标" if tile == "*" else "登记")
            if tile in "123" and int(tile)>state[4]: events.append("暂缓")
            if tile == "E" and remaining[nxt]: events.append("借道")
            pending.append((nxt, prefix+tuple(events)))
    return families, routes


def audit():
    records, report, motifs, shapes, issues = [], [], Counter(), set(), []
    families = defaultdict(set)
    route_count = 0
    for n, family in enumerate([("单轴反推",), ("翻面","中途改装"), ("冰上滑行",), ("余速补推",)],1):
        families[family].add(n)
    for n, (title, hint, board, tail) in enumerate(read_floors(), 5):
        from ratchet_routes import MISSIONS, layout
        if n in MISSIONS:
            row={"n":n,"chapter":CHAPTERS[(n-1)//10]}
            row["moves"]=layout(row,False)
            records.append(row)
            continue
        path, outgoing, remaining = solve(board, n >= 31)
        if not path:
            issues.append(f"{n} {title} 无解")
            continue
        strategies, count = strategy_families(board, path[0], outgoing, remaining, tail)
        route_count += count
        for family in strategies:
            families[family].add(n)
        # Invariant under translation, rotation and reflection.
        variants = []
        for flip in (False, True):
            for rotation in DIRECTIONS:
                pairs = [((p.conjugate() if flip else p)*rotation, t) for p, t in board.items()]
                origin = next(p for p, t in pairs if t == "S")
                variants.append(tuple(sorted((*point(p-origin), t) for p, t in pairs)))
        shape = (min(variants), tail)
        if shape in shapes:
            issues.append(f"{n} {title} 镜像重复")
        shapes.add(shape)
        seen = {path[0][0]}
        notes, codes, moves = [], [], []
        heading = 1
        notes.append("在起点改装：喷口朝西，回转盘装在贴地的底面" + ("，跨隙足朝东" if n >= 31 else "") + "。")
        sockets = {p for p in board if len(list(destinations(board,p,n>=31)))>=3}
        pending=[(path[0],1)]
        visited=set()
        while pending:
            state, incoming=pending.pop()
            if (state,incoming) in visited: continue
            visited.add((state,incoming))
            for nxt in outgoing[state]:
                if remaining.get(nxt)!=remaining[state]-1: continue
                delta=nxt[0]-state[0]
                out=delta/abs(delta)
                if out!=incoming: sockets.add(state[0])
                pending.append((nxt,out))
        for prev, now in zip(path, path[1:]):
            pos, amber, lit, spent, number = prev
            target = now[0]
            tile = board[target]
            distance = abs(target-pos)
            direction = (target-pos)/distance
            name = HEADINGS[DIRECTIONS.index(direction)]
            turns = (DIRECTIONS.index(direction)-DIRECTIONS.index(heading)) % 4
            heading = direction
            action = "跨隙" if distance == 2 else "点火"
            choice = outgoing[prev]
            facts, reason = [], []
            if target in seen and tile != "+":
                facts.append("回访")
                reason.append("沿已走过的格子返回下一条支路")
            if distance == 2:
                facts.append("跨岸")
                reason.append("相邻格悬空，先确认隔岸有落点")
            if tile == "+":
                facts.append("换琥珀" if now[1] else "换蓝")
                reason.append("在加号停稳，把通行权交给" + ("琥珀门" if now[1] else "蓝门"))
            elif tile in "ab":
                facts.append("过色门")
                reason.append("当前相位允许通过这扇门")
            elif tile == "x":
                facts.append("烧桥")
                reason.append("进入后这里会封闭，后程必须避开它")
            elif now[2] != lit:
                facts.append("点灯" if tile == "*" else "登记")
                reason.append("停稳点亮独立信标" if tile == "*" else f"轮到 {tile} 号，停稳登记")
            elif tile.isdigit() and int(tile) >= number:
                facts.append("暂缓")
                reason.append(f"先经过 {tile} 号，下一份有效登记是 {number} 号")
            elif tile == "E":
                facts.append("离站" if now == path[-1] else "借道出口")
                reason.append("目标已齐，驶入" + ("跑道" if tail else "升降梯") if now == path[-1] else "尚有目标，此时把出口当作过道")
            if not reason:
                reason.append("比较岔口，向下一处任务靠近" if len(choice) > 2 else "对准下一个可停靠格")
            alternative = next((s for s in choice if s not in remaining), None)
            if alternative:
                reason.append(f"若先去 {coord(alternative[0])}，按停靠规则将失去完成全部任务的路线")
            elif len(choice)>1:
                other = next((s for s in choice if s != now and remaining[s] > remaining[now]), None)
                if other:
                    reason.append(f"改走 {coord(other[0])} 仍可完成，但至少多走 {remaining[other]-remaining[now]} 步")
                else:
                    reason.append("这里有等长可行路线，可任选一条")
            else:
                reason.append("此时只有这一个可进入的相邻或隔岸落点")
            if facts and (not codes or codes[-1] != facts):
                codes.append(facts)
            aim = f"回转盘逐次转 {turns} 次至{name}，" if turns else f"保持向{name}，"
            notes.append(f"{coord(pos)} → {coord(target)}　{aim}{action}。{'；'.join(reason)}。")
            moves.append(("J" if distance == 2 else "P") + str(DIRECTIONS.index(direction)))
            seen.add(target)
        try:
            direction = add_runway(board, tail)
        except ValueError as error:
            issues.append(f"{n} {title} {error}")
            continue
        if tail:
            sockets.add(path[-1][0])
            moves.append(("B" if tail == "boost" else "I") + str(DIRECTIONS.index(direction)))
            codes.append(["余速补推" if tail=="boost" else "冰上滑行"])
            notes += (["在检修台对准冰道，点火，观察余速。", "冷却后在滑行中补推，通过橙带。", "在接收甲板停稳，最后推入电梯。"] if tail == "boost"
                      else ["在检修台对准冰道，点火滑到第二块冰。", "停稳后再次点火，借终点的摩擦停靠。"])
        signature = "/".join("+".join(f) for f in codes)
        motifs[signature] += 1
        if motifs[signature] > 3:
            issues.append(f"{n} {title} 决策重复 {signature}")
        cells = [[*point(p), tile] for p, tile in board.items()]
        records.append(dict(n=n,title=title,hint=hint,chapter=CHAPTERS[(n-1)//10],cells=cells,moves=moves,
                            sockets=[point(p) for p in sorted(sockets,key=lambda p:(p.imag,p.real))]))
        report += [f"### {n:02}　{title}", "", hint, "", "　→　".join(signature.split("/")), ""]
        report += [f"{i}. {note}" for i, note in enumerate(notes, 1)] + [""]
    issues.extend(f"粗粒度路径超过三关：{family} {sorted(ids)}"
                  for family, ids in families.items() if len(ids)>3)
    if issues:
        sys.exit("\n".join(issues))
    assert len(records) == 96
    shared = sorted((ids for ids in families.values() if len(ids)>1), key=lambda ids: sorted(ids))
    summary = ["## 重复度复核", "",
               f"原四层采用教学路线。对新增 96 层，在停靠模型中枚举全部 {route_count} 条最短路线，并抹去回访、门色和连续同类目标的数量。按出现的不同楼层数计，同关多条等长路线只计一次。", "",
               f"同一粗粒度策略最多覆盖 **{max(map(len,families.values()))} 层**。发生重合的楼层组如下。", ""]
    summary += ["- " + "、".join(str(i) for i in sorted(ids)) for ids in shared]
    return records, summary + [""] + report, motifs


if __name__ == "__main__":
    records, report, motifs = audit()
    from arrival_routes import write_routes
    write_routes(records,False)
    print(f"{len(records)} expansion floors, {len(motifs)} decision sequences, maximum {max(motifs.values())} occurrences")
