"""Generate runtime boards directly from the paired course, without Unreal."""
import json
from pathlib import Path

ROOT = Path(__file__).resolve().parent
REWARDS = {3:"Roller", 6:"Gyro", 16:"Vault", 19:"Magnet", 25:"Thruster"}
tokens=dict(zip("SE.MI!*+baxAC~B","LiftStart LiftExit Deck Workshop Ice SpeedBump Beacon Toggle BlueGate AmberGate Fuse Anchor Reverse Glide Brake".split()))


tokens["r"]="Toggle"

def floor_id(n):
    if n>=26: return f"{n:02}_Vertical"
    suffix = {1:"Ignition", 2:"Reorient", 3:"Drift", 4:"Momentum"}.get(n,"Orbital")
    return f"{n:02}_{suffix}"


def boards(rows):
    stock = ["Thruster"]
    for n,row in enumerate(rows,1):
        assert row["n"] == n
        for hard in (False,True):
            plan = row["hard" if hard else "normal"]
            if len(plan["cells"][0])==4:
                tiles=[]
                for x,y,z,t in plan["cells"]:
                    name=tokens[t]
                    tiles.append(dict(x=x,y=y,z=z,surface=f"/Game/PushBox/Surfaces/{name}.{name}",
                                      start=t=="S",exit=t=="E"))
                assert len({(t["x"],t["y"],t["z"]) for t in tiles})==len(tiles)
                assert all(sum(t[k] for t in tiles)==1 for k in ("start","exit"))
                ex=next(t for t in tiles if t["exit"])
                assert not any(t["x"]==ex["x"] and t["y"]==ex["y"] and t["z"]>ex["z"] for t in tiles)
                yield floor_id(n)+("_Hard" if hard else "")+".json",dict(
                    version=2,title=f'{n:02}  {row["title"]}',hint=plan["hint"],tiles=tiles,
                    modules=[dict(type="/Script/PushBox.PB"+m,face=-1) for m in stock])
                continue
            tiles = []
            for x,y,t in sorted(plan["cells"],key=lambda c:(c[1],c[0])):
                name = tokens[t]
                tiles.append(dict(x=x,y=y,surface=f"/Game/PushBox/Surfaces/{name}.{name}",
                                  start=t=="S",exit=t=="E",socket=[x,y] in plan["sockets"],roll=t=="r"))
            assert len({(t["x"],t["y"]) for t in tiles}) == len(tiles)
            assert all(sum(t[k] for t in tiles)==1 for k in ("start","exit"))
            assert sum(t["socket"] for t in tiles)==len(set(map(tuple,plan["sockets"])))
            hint = plan.get("hint",row["focus"]+("\n"+row["extra"] if hard else ""))
            if n==1 and not hard:
                hint = "在起点点击「改装组件」，把推进器装到西面。\n按对应方向键或点击方向按钮，向金色电梯推进。"
            data = dict(version=1,title=f'{n:02}  {row["title"]}',hint=hint,sealGyro=False,tiles=tiles,
                        modules=[dict(type="/Script/PushBox.PB"+m,face=-1) for m in stock])
            yield floor_id(n)+("_Hard" if hard else "")+".json",data
        if n in REWARDS:
            stock.append(REWARDS[n])


def export(rows,check=False):
    # bake_course also runs this file via runpy inside Unreal.
    import runpy
    guide = runpy.run_path(str(ROOT/"course_guides.py"))["guide"]
    pages = {floor_id(row["n"])+("_Hard" if hard else ""):guide(row,hard)
             for row in rows for hard in (False,True)}
    book = ROOT/"Guides.json"
    if not check:
        book.write_text(json.dumps(pages,ensure_ascii=False,indent=2)+"\n",encoding="utf8")
    assert json.loads(book.read_text(encoding="utf8"))==pages, "Regenerate Guides.json"
    output = ROOT/"Boards"
    output.mkdir(exist_ok=True)
    expected = dict(boards(rows))
    for name,data in expected.items():
        path = output/name
        if not check and (not path.exists() or json.loads(path.read_text(encoding="utf8"))!=data):
            tmp = path.with_suffix(".json.tmp")
            tmp.write_text(json.dumps(data,ensure_ascii=False,indent=2)+"\n",encoding="utf8")
            tmp.replace(path)
        assert json.loads(path.read_text(encoding="utf8"))==data,path
    assert set(expected)=={p.name for p in output.glob("*.json")}, "Unexpected campaign files"


if __name__=="__main__":
    export(json.loads((ROOT/"Course.json").read_text(encoding="utf8")))
