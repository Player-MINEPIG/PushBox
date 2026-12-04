"""Playable syllabus. Rows in each drawing run north to south, columns west to east."""
import json
from pathlib import Path
from ratchet_routes import search

ROOT = Path(__file__).resolve().parent
CHAPTERS = ("点火与翻身", "转向与回路", "路径与装配", "跨隙与磁引", "综合航行")
ROLLER_FLOOR, GYRO_FLOOR, VAULT_FLOOR, MAGNET_FLOOR = 4, 7, 17, 20


def board(drawing, sockets="", actions=""):
    cells = []
    seats = [list(map(int, pair.split(","))) for pair in sockets.split()]
    for y, line in enumerate(drawing.split("/")):
        for x, tile in enumerate(line):
            if tile == "-":
                continue
            if tile == "@":
                seats.append([x, y])
                tile = "."
            cells.append([x, y, tile])
    return dict(cells=cells, sockets=seats, actions=actions.split())


# Each pair names a decision that has to survive the harder layout, then its extension.
# A supplied witness permits mixed mounts (roller, sideways foot, or a vertical foot).
PAIRS = [
    ("点火", "看喷口的反方向，连续点火走完直道。", "电梯在背后。先向反方向取灯，走到尽头换向，穿过起点返航。",
     board("S.E",actions="F0 P0 P0"),
     board("E.S.*M")),
    ("冰上多一格", "一次点火会滑过两格。先观察停点，再决定何时补推。", "去程滑过加号保住蓝门供电。取灯掉头后，逐格推进停在加号上，打开起点背后的琥珀门。",
     board("SIIIE",actions="F0 I0"),
     board("EaSII+b*M","","F0 D0 P0 P0 F2 P2 P2 P2 Z2 P2 P2 P2")),
    ("趁还在滑", "保留第一次点火的余速，在冰面补推越过减速带。", "第一次点火后先滑到第二格冰上停稳，把它当作真正的起跑点。再连续加速，滑过加号而不停，带着余速越过减速带，保住蓝门供电。",
     board("SIII!.E",actions="F0 B0"),
     board("SIIII+!bE","","F0 Z0 B0")),
    ("把底面翻过来", "沿直道接近拐角，把一次翻滚留给侧面的出口。", "两排路都能走，但只能横移一次。先取南排的灯，从两盏灯之间向北翻，再沿原方向推进。喷口要留在滚轴上。",
     board("S../--E",actions="F0 L1 P0 P0 R1"),
     board("-....*E/S..*...","","F0 L3 P0 P0 P0 P0 R3 P0 P0")),
    ("没有工位的尽头", "信标旁没有工位。出发前就要备好反向动作，可以推进去、翻回来，也可以把喷口装在顶面，翻进去再推回来。", "先穿蓝门取灯并撤回，再用同样的往返办法触发另一侧的换相台。提前换相会封住取灯路线。",
     board("S*/./E",actions="F0 L2 P0 R2 F1 P1 P1"),
     board("MbS+/*-a/--E",actions="F2 P2 P2 F1 L3 P1 R3 F0 P0 P0 L2 P0 R2 F1 P1 P1")),
    ("冰缘翻身", "让减速带把箱子弹回冰道末格，再从冰面横滚进站。", "蓝门开着会滑过侧道。先向西推进到加号，向东翻回起点。把推进方向改为东，滚筒改为向北。分两次点火，借关闭的蓝门停在冰缘，再向北翻入侧道继续推进。",
     board("SIII!/---E",actions="F0 L1 K0 R1"),
     board("----*.E/+SIIIb..","","F2 L0 P2 R0 F0 L3 K0 R3 P0 P0")),
    ("转座试车", "回转盘贴住转座，转一次让喷口对准出口。", "先从电梯倒推。必须向西回到中央转座，才能再转向南。第一次从西侧进入就向北转，沿三个反向转座取灯。回来时同一转座又能用一次。",
     board("S.@/--./--E"),board("--E..C/--.--./S.@.*C/--*--./--C..C","","F0 G P0 P0 Y P1 P1 Y P0 P0 P0 Y P3 P3 Y P2 P2 P2 Y P3 P3")),
    ("借门刹车", "先用关闭的琥珀门刹车，从冰面横滚上转座再转向。换相后再穿过同一扇门。", "先穿蓝门到对岸取灯。到工位后往返触发东侧加号，主动关闭身后的蓝门。向西返回时借门刹车，向北翻上加号，重新打开蓝门。回转盘预装在北面，翻完才能转向出口。",
     board("----E/SIIIa/---+./---MM","3,2", "F0 L1 N1 K0 R1 Y P1 F0 P0 F3 P3 P3 P3"),
     board("--E/--b/--*/--+/SbIII*M+","2,3","F0 P0 I0 P0 F0 L2 P0 R2 F2 L3 N3 P2 K2 R3 Y P3 P3 P3")),
    ("熔丝留路", "跨过单程桥就不能回来，先收齐近岸信标。", "把中间的熔丝留给回程。在它西侧向北翻到平行通道，沿上排取灯。把盘预装在北面，翻完贴地，在东端连续右转两次，沿下排过桥取第二盏灯。",
     board("@.Sx.*E/.-x/@*@","2,2","F1 G P1 P1 Y P2 P2 Y P3 P3 Y P0 P0 P0 P0 P0 P0"),
     board("E*.S.x.C/----.*.C","","F0 L1 N1 P0 R1 P0 P0 P0 Y P3 Y P2 P2 P2 P2 P2 P2 P2")),
    ("双相归港", "先穿蓝门取灯并返回，再换相进入琥珀舱。", "蓝舱没有掉头工位。第一次经过十字路口要直行，别提前换相。越过近处转座去取灯，从最远的转座绕到加号背面，回到路口时保持直行。",
     board("S..b*.M/--+/--a/--*/--E","0,0 2,0"),
     board("--E/--*/--a/S.@b@*@/--+-.-./--@.@.@","","F0 G P0 P0 P0 P0 P0 P0 Y P1 P1 Y P2 P2 P2 P2 Y P3 P3 P3 P3 P3")),
    ("经过与停靠", "同一个加号要经过两次。一次停稳换相，另一次利用冰面余速滑过，保持门色。普通关去程滑过，返程停稳。", "冰道移到了另一侧。去程必须停在加号上给两扇琥珀门供电，回程从右门向左补推滑过加号，保住出口供电。",
     board("---E/---a/SII+b*M","3,2","F0 G D0 P0 P0 F2 G P2 P2 P2 Y P3 P3"),
     board("Ea+IIa*M/--./--S","2,0","F3 G P3 P3 Y Z0 P0 P0 P0 F2 P2 P2 D2 P2")),
    ("留一座桥", "普通关先从出口倒推。换相后蓝门会关闭，所以去程要用带蓝门的桥，把另一座留给回程。先横滚到信标所在的桥。在对岸工位往返触发加号，再把滚筒装到底面、回转盘装到北面。翻回北道后向西，到转座再转向出口。", "蓝门换到了北桥，信标仍在南桥。先沿北桥直行，到对岸再翻进工位。在工位往返换相，回转盘装北面，滚筒装底面。沿南桥返回，点亮信标再向北翻，到转座转向出口。翻得太早会撞上已经烧掉的桥，或漏掉信标。",
     board("--E/--a/S.@.x../--.*xbM+",
           actions="F0 L1 P0 P0 R1 P0 P0 P0 P0 F0 L2 P0 R2 F2 L3 N3 R3 P2 P2 P2 P2 Y P3 P3"),
     board("--E/--a/S.@.xb./--.*x.M+",
           actions="F0 L1 P0 P0 P0 P0 P0 P0 R1 F0 L2 P0 R2 F2 L3 N3 P2 P2 P2 R3 P2 Y P3 P3")),
    ("同路异相", "普通关在加号上第一次转向南，第二次从东侧回来转向北。南侧工位左边的灯需要留好退路。回到工位后重装，向东推进，横滚到下排取灯，让回转盘在翻身后贴地。沿逆时针转座绕回路口。", "第一次过加号直行，穿琥珀门后向南翻，到工位往返取灯。两次西行都把回转盘装到北面。第一次在门东向北翻，回路口切蓝，转向北，再沿蓝门支路取灯回工位。第二次先穿蓝门再向北翻。第三次进路口切回琥珀相，转向北后直行离站。",
     board("---E/---b/S..+...C/---a---./---x.*.C/--*M...C","3,2",
           "F0 G P0 P0 P0 Y P1 P1 P1 F2 L0 P2 R0 F0 L3 N3 P0 R3 P0 P0 P0 Y P3 P3 Y P2 P2 P2 P2 Y P3 P3"),
     board("--E/--a/--@b.*@/--.---./--.---./S.+.a../---.b.M*","2,5",
           "F0 L1 P0 P0 P0 P0 P0 R1 P0 F0 L2 P0 R2 F2 L3 N3 P2 R3 P2 P2 P2 Y P3 P3 P3 Y P0 P0 P0 P0 Y P1 P1 P1 P1 F2 L3 N3 P2 P2 P2 R3 P2 Y P3 P3 P3 P3 P3")),
    ("翻面接盘", "底面留给滚筒，把回转盘装在翻身后贴地的侧面。", "第一次穿过反向转座时，底面仍是向北的滚筒。先去东侧换相，再翻上外侧转座，北面的盘随之贴地。转向穿琥珀门取灯，从北侧经过第二个加号恢复蓝相。回到先前的转座，向西穿过起点和蓝门。",
     board("S../--@/-E@",actions="F0 L1 N1 P0 P0 R1 Y P1 Y P2"),
     board("EbS.C+./----+b@/----.-a/----@*@","","F0 L1 N1 P0 P0 P0 P0 R1 Y P1 P1 Y P2 P2 Y P3 P3 P3 Y P2 P2 P2 P2")),
    ("翻入才换相", "R+ 只在翻入时换相。普通关的死巷里要翻进去、推回来，先把喷口装在顶面。穿过琥珀门之前重新装配，向南翻入第一块 R+ 取灯。让回转盘随翻身贴地，推进经过第二块 R+ 保住蓝相。", "R+ 只在翻入时换相。先穿蓝门。两块 R+ 中间的普通格才是翻入点，否则会切断第二扇蓝门。到工位后再把喷口装在顶面，翻入尽头的 R+，推回工位。换装回转盘，从南侧经琥珀门离站。",
     board("rSa.../---r*rb@/-------./-------E",actions="T L2 R2 P0 F0 L1 N1 P0 P0 R1 P0 P0 P0 P0 Y P1 P1"),
     board("Sb.../--r.r*bMr/-------./-----Ea@",actions="F0 L1 P0 P0 P0 R1 P0 P0 P0 P0 T L0 R0 P2 F1 G P1 P1 Y P2 P2")),
    ("给第二次点火留距离", "从减速带倒数三格，那才是横滚的落点。喷口朝西，滚筒向南。第一段等箱子明显减速、还没停稳时补推，停在两条冰道刚好重叠的位置。横滚后重新起步，这次冷却一好就补推。", "出口要蓝相，不能翻入两侧的 R+。第一段比普通关更早补推，对准中间转座。出发前把转盘装在南面，向南翻后就能贴地转向。沿纵向冰道趁余速补推越带，末端再转向西。",
     board("SIIIIIIII/------III!.E",actions="F0 L1 Coast6 R1 Rush4 P0"),
     board("SIIIIIIII/------r@r/------III/------III/------III/------!!!/------.../----Eb@@@","6,1 8,1",
           "F0 L1 N1 Coast7 R1 Y B1 Y P2 P2 P2")),
    ("跨隙试航", "观察断口宽度，把跨隙足朝向隔岸落点。", "电梯看似一跳就到，但还没点灯。先向东跳，利用两座转座依次把同一只脚掌转向南、西。点灯后从侧面跳进电梯。",
     board("S-E"),
     board("S-@/---/E-*","2,2","V0 G J0 Y J1 Y J2")),
    ("原路跨回", "先越过同一断口取灯，在远岸反装跨隙足，再跳回近岸。", "先找回程落点。换相后蓝门会关闭，必须从更西侧跳回琥珀门。向东推进，脚掌朝北，从蓝门横跳。沿岸换相、转两次取灯，让脚掌朝南、推力朝西，再对准琥珀门起跳。",
     board("ES-*M"),
     board("----Sb/------/E.a--x.+@/--------./--....*.@","","F0 V1 G P0 J1 P0 P0 P0 Y P1 P1 Y P2 P2 P2 P2 P2 P2 J3 P2 P2")),
    ("侧向起跳", "在出发前把推力和跨隙方向分配到垂直的两个面，横跳到熔丝上，沿原航向推进后再转弯。", "近处也有落点，但跳过去会漏掉远岸的灯。先走到远端转座，让脚掌和喷口一起转向。沿南岸推进，再向西跳到熔丝上。",
     board("S../---/--x.@/----./----E",actions="F0 V1 G P0 P0 J1 P0 P0 Y P1 P1"),
     board("S...@/----*/.-x-./.-./C.E","","F0 V1 G P0 P0 P0 P0 Y P1 P1 J2 P1 P1")),
    ("第一枚磁锚", "把磁引器朝向对岸的 U 形磁锚，牵引落地后推进一格。", "磁锚就在正前方，但中间的转座会挡住牵引。先用脚掌跨上转座，转动后让磁引器朝东、喷口向南。倒推出发时磁引器应装在北面。",
     board("S---AE",actions="F0 A0 Q0 P0"),
     board("S..-@---A/--------./--------E","","F0 V0 A3 G P0 P0 J0 Y Q0 P1 P1")),
    ("双轴牵引", "磁引器正对隔空的 U 形磁锚。到岸后用逆时针转座调整喷口，在速滑道上一次点火，借制动台停下。", "两次牵引共用一个磁引器。第一次横向吸附，第二次借逆时针转座同时校准磁引方向和滑行方向。",
     board("------E/------B/------~/------~/S---A.C",actions="F0 A0 G Q0 P0 P0 Y W3 P3"),
     board("EB~~A/-----/-----/-----/----C/S---A",actions="F3 A0 G Q0 P3 Y Q3 W2 P2")),
    ("把顶面送到前方", "翻滚会改变跨隙足朝向。用一次翻身把顶面的脚掌送向断口，保留侧推和通向远岸的磁引器。", "翻身后脚掌还没有对准断口。让回转盘也随翻滚落到底面，一次转向同时校准脚掌和喷口。",
     board("S./-./--/-.*---AE",actions="F0 L1 U A0 P0 R1 J1 P0 Q0 P0"),
     board("--@-+/S..-a/-----/-----/-----/----A/----E","","F0 L3 U N3 A0 P0 P0 R3 Y J0 P1 Q1 P1")),
    ("门色随跳", "短断口用脚掌往返，长断口要站到门上才能看到磁锚。先规划门色，再决定何时换装。", "两岸门色对调。先在侧舱换相去琥珀岛取灯，回来再去同一侧舱恢复蓝相，最后从蓝门牵引离站。",
     board("M*b-Sa---A*E/----./----./----M+@/----.-./----@.@",actions="F2 V2 J2 P2 P2 F0 V0 P0 P0 J0 F1 P1 P1 P1 F0 G P0 P0 Y P1 P1 Y P2 P2 Y P3 P3 P3 P3 P3 F0 A0 P0 Q0 P0 P0"),
     board("M*a-Sb---A*E/----+",actions="F1 L3 P1 R3 F2 V2 G J2 P2 P2 F0 V0 P0 P0 J0 F1 L3 P1 R3 F0 A0 P0 Q0 P0 P0")),
    ("归航窗口", "先在近岸取灯，跨过熔丝断口，换相取远岸灯，再对准冰道补推越带。", "远岸没有工位。过熔丝前要把脚掌与喷口垂直安装，横跳换相后在落点转向冰道助跑。",
     board("M*S-x+a*@/--------I/--------I/--------I/--------!/--------./------E.@"),
     board("M*S.x/-----/----+/----a/----*/----I/----I/----I/----!/----./--E.@","4,2","F2 P2 P2 F0 P0 P0 F0 V1 G P0 P0 J1 Y P1 P1 B1 Y P2 P2")),
    ("五面归航", "用跨隙足越过窄缝，用磁引器越过宽缝。转座会同时改变两件工具和喷口的方向，返程要落在另一块熔丝上。", "起点再错开一格。底面装滚筒、顶面装脚掌，南面预装回转盘。横滚后先向南跳，向东推进，再同时转动磁引器和脚掌。",
     board("S-x*@---A/--------./--------./-----Ex-@",actions="F0 V0 A3 G J0 P0 P0 Y Q0 P1 P1 P1 Y J2 P2"),
     board("S./-./--/-x*@/----/----/----/-x-A/-E",actions="F0 L1 U N1 A0 P0 R1 J1 P0 P0 Y Q1 J2 P1")),
]


# Each lesson names only the skill being practised, keeping the route behind Esc.
LESSONS = [
    ("适应 · 推进器","P"), ("精通 · 冰面滑距","P"), ("精通 · 余速","P"),
    ("适应 · 翻滚器","R"), ("精通 · 往返","R"), ("精通 · 冰缘","R"),
    ("适应 · 回转盘","Y"), ("精通 · 贴地转向","RY"), ("精通 · 单程路线","Y"),
    ("精通 · 分岔","Y"), ("综合 · 速度与门色","Y"), ("综合 · 留桥与换装","RY"),
    ("综合 · 多次进场","RY"), ("综合 · 翻面装配","RY"), ("综合 · 触发方式","RY"),
    ("综合 · 滑距与助跑","PR"), ("适应 · 跨隙足","J"), ("精通 · 往返起跳","J"),
    ("精通 · 横向跨隙","JY"), ("适应 · 磁引器","Q"), ("精通 · 牵引与制动","QY"),
    ("精通 · 翻面牵引","QRJ"), ("精通 · 分岸供电","QJ"),
    ("综合 · 长程规划","JY"), ("综合 · 五面归航","JYQ"),
]


def generate():
    rows=[]
    for n,(title,focus,extra,normal,hard) in enumerate(PAIRS,1):
        for plan in (normal,hard):
            tiles={complex(x,y):t for x,y,t in plan["cells"]}
            assert list(tiles.values()).count("E")==list(tiles.values()).count("S")==1,n
            seats={complex(x,y) for x,y in plan["sockets"]}
            assert seats<=tiles.keys(),n
            if not plan["actions"]:
                route=search(tiles,seats,n>=VAULT_FLOOR,False)
                if not route:
                    raise ValueError((n,plan is hard,"no route"))
                actions=route[0]
                plan["actions"]=[a for a in actions if (a!="G" or "Y" in actions)
                                 and (not a.startswith("V") or any(b.startswith("J") for b in actions))]
        if n in (2,3,4,6,7,8,9,10,12,13,14,15,16,17,18,19,20): hard["hint"]=extra
        rows.append(dict(n=n,lesson=LESSONS[n-1][0],title=title,chapter=CHAPTERS[(n-1)//5],focus=focus,extra=extra,normal=normal,hard=hard))
    from vertical_course import generate as vertical
    return rows+vertical()


if __name__=="__main__":
    rows=generate()
    (ROOT/"Course.json").write_text(json.dumps(rows,ensure_ascii=False,separators=(",",":")),encoding="utf8")
    from export_boards import export
    export(rows)
