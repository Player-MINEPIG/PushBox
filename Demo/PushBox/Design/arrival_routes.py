"""Export player inputs through the first contact with an unlocked exit."""
from pathlib import Path
import json
from ratchet_routes import prepare

DESIGN=Path(__file__).resolve().parent
DIR=(1,1j,-1,-1j)
NAMES="东北西南"
MOTION={"J":"跨越一格断口","I":"沿冰面滑行并补推","B":"保留冰面余速并补推越带","R":"沿底面箭头翻滚","P":"推进一格"}
LANDING={"M":"可以为下一段调整装配。","*":"在格心停稳，检查剩余的暗灯。",
         "+":"停稳会翻转两色门。","a":"此时琥珀门应当开放。","b":"此时蓝门应当开放。",
         "x":"离开后不能再进入这格熔丝。","R":"滚入时可点亮滚压触点。"}

# Decision points attach to actual landings in each early mission, including
# wrong-order consequences. Coordinates are shared by the two variants here.
DECISIONS={
    6: {(1,0,"E"):"电梯就在脚下，仍然是灰色。可以安全穿过，先找到返程工位。",
        (3,0,"*"):"灯亮了，但目前的喷口只会把方块推得更远。继续去工位。"},
    7: {(1,0,"."):"再点一次火会冲进真空。现在才该用起点预装的滚筒。",
        (1,1,"*"):"翻完后滚筒已经离地，侧面的喷口仍可推动方块沿直道前进。"},
    8: {(6,0,"*"):"越带的时机已经过去。等接收格把方块停稳，再花掉这一次转向。"},
    9: {(1,0,"*"):"这盏灯在熔丝的起点侧。若先跨桥，就只能重试才能回来取灯。",
        (3,0,"x"):"红桥已经熔断。检查近岸任务是否收齐，再看对岸的落脚点。"},
    10:{(3,0,"*"):"保留蓝相，离开蓝舱的路还要再走一次。",
        (1,1,"+"):"现在蓝门关闭，琥珀门开放。观察已经点亮的蓝舱信标。",
        (1,4,"+"):"两灯齐了，最后一段却要过蓝门。在这里停稳把电源切回来。"}
}

def write_routes(rows,hard):
    field="actions" if hard else "moves"
    guide=["# 困难航线决策复核" if hard else (DESIGN/"AuditIntro.md").read_text(encoding="utf8").rstrip(),
           "", "有星标的楼层要先在每盏灯上停稳。灰色电梯可借道，转为金色后接触即离站。滚压触点与编号台可选做。",""]
    for row in rows:
        prepare(row,hard)
        board={complex(x,y):t for x,y,t in row["cells"]}
        dark={p for p,t in board.items() if t=="*"}
        pos=next(p for p,t in board.items() if t=="S")
        heading=0
        explained=set()
        moves=[]
        needs_gyro="Y" in row[field]
        needs_vault=any(m.startswith("J") for m in row[field])
        guide.extend([f'### {row["n"]:02}　{row.get("title","困难航线")}',"",row["hint"],""])
        for action in row[field]:
            if (action=="G" and not needs_gyro) or (action.startswith("V") and not needs_vault): continue
            moves.append(action)
            op=action[0]
            d=int(action[1]) if len(action)>1 else heading
            if op=="F":
                heading=d
                text=f"在工位把推力调到{NAMES[d]}，核对离站后的第一段直道。"
            elif op=="V": text=f"将跨隙足装在{NAMES[d]}面，预测对岸落点。"
            elif op=="G": text="将回转盘装在底面，让盘面能够贴住转座。"
            elif op=="L": text=f"把滚筒装到底面，将箭头调向{NAMES[d]}，保留翻身后需要的侧向推力。"
            elif op=="Y":
                heading=(heading+1)%4
                text=f"在转座转向{NAMES[heading]}，用掉本次停靠的转向机会。"
            else:
                pos+=DIR[d]*{"I":4,"B":6,"J":2}.get(op,1)
                tile=board[pos]
                dark.discard(pos)
                note=f"轮到 {tile} 号时，停稳即可登记。" if tile in "123" else LANDING.get(tile,"")
                if tile=="E": note="电梯仍为灰色，借道前往剩余信标。" if dark else "金色电梯离站。"
                key=(int(pos.real),int(pos.imag),tile)
                if key not in explained:
                    note=DECISIONS.get(row["n"],{}).get(key,note)
                    explained.add(key)
                text=f"向{NAMES[d]}{MOTION[op]}，抵达 ({int(pos.real)}, {int(pos.imag)})。{note}"
            guide.append(f"{len(moves)}. {text}")
            if board[pos]=="E" and not dark: break
        assert board[pos]=="E" and not dark,row["n"]
        row[field]=moves
        guide.append("")
    (DESIGN/("HardPlans.json" if hard else "FlightPlans.json")).write_text(json.dumps(rows,ensure_ascii=False,separators=(",",":")),encoding="utf8")
    archive = DESIGN.parents[2]/".local"/"legacy-reviews"
    archive.mkdir(parents=True, exist_ok=True)
    (archive/("hard.md" if hard else "normal.md")).write_text("\n".join(guide),encoding="utf8")
