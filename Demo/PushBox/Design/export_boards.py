"""Export the active paired campaign from its saved UE maps, including training."""
import json
from pathlib import Path
import unreal as ue

project=Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_dir()))
output=project/"Design/Boards"
course=json.loads((project/"Design/Course.json").read_text(encoding="utf8"))
campaign=ue.load_asset("/Game/PushBox/Campaign/PairedCampaign")
levels=ue.get_editor_subsystem(ue.LevelEditorSubsystem)
actors=ue.get_editor_subsystem(ue.EditorActorSubsystem)
training="Floor01_Ignition"
tokens=dict(zip("SE.MI!*+baxAC~B","LiftStart LiftExit Deck Workshop Ice SpeedBump Beacon Toggle BlueGate AmberGate Fuse Anchor Reverse Glide Brake".split()))


tokens["r"]="Toggle"

def modules(grants):
    return [{"type":g.get_editor_property("module").get_path_name(),"face":-1} for g in grants]


def export(entry,row,hard,stock):
    n=row["n"]
    name=("Hard" if hard else "Normal")+f"{n:02}"
    path=training if not hard and n==1 else "Paired/"+name
    assert levels.load_level("/Game/PushBox/Maps/"+path)
    contents=actors.get_all_level_actors()
    room=next(a for a in contents if isinstance(a,ue.PBRoom))
    prop=room.get_editor_property
    assert prop("floor_id")==entry.get_editor_property("floor_id") and prop("hard")==hard
    tiles=[]
    for tile in contents:
        if not isinstance(tile,ue.PBTile):
            continue
        pos=tile.get_actor_location()
        x,y=round(pos.x/100),round(pos.y/100)
        assert abs(pos.x-x*100)<.01 and abs(pos.y-y*100)<.01
        tiles.append(dict(x=x,y=y,surface=tile.get_editor_property("surface").get_path_name(),
                          start=tile==prop("start_tile"),exit=tile==prop("exit_tile"),
                          socket=tile.get_editor_property("turn_socket"),roll=tile.get_editor_property("roll_contact")))
    tiles.sort(key=lambda t:(t["y"],t["x"]))
    plan=row["hard" if hard else "normal"]
    actual={(t["x"],t["y"]):t["surface"].split(".")[-1] for t in tiles}
    expected={(x,y):tokens[t] for x,y,t in plan["cells"]}
    assert actual==expected and len(actual)==len(tiles),(name,actual,expected)
    assert {(t["x"],t["y"]) for t in tiles if t["socket"]}==set(map(tuple,plan["sockets"])),name
    assert {(t["x"],t["y"]) for t in tiles if t["roll"]}=={(x,y) for x,y,t in plan["cells"] if t=="r"},name
    assert sum(t["start"] for t in tiles)==sum(t["exit"] for t in tiles)==1
    assert all(t["start"]==(actual[t["x"],t["y"]]=="LiftStart") and
               t["exit"]==(actual[t["x"],t["y"]]=="LiftExit") for t in tiles)
    data=dict(version=1,title=str(prop("title")),hint=str(prop("hint")),sealGyro=prop("seal_gyro"),
              tiles=tiles,modules=list(stock))
    if n==1 and not hard:
        data["hint"]="在起点点击「改装组件」，把推进器装到西面。\n按对应方向键或点击方向按钮，向金色电梯推进。"
    return str(prop("floor_id"))+("_Hard" if hard else "")+".json",data


stock=[]
boards={}
for entry,row in zip(campaign.get_editor_property("floors"),course,strict=True):
    stock.extend(modules(entry.get_editor_property("arrival_grants")))
    for hard in (False,True):
        filename,data=export(entry,row,hard,stock)
        assert filename not in boards
        boards[filename]=data
    stock.extend(modules(entry.get_editor_property("exit_grants")))
output.mkdir(parents=True,exist_ok=True)
for filename,data in boards.items():
    path=output/filename
    encoded=json.dumps(data,ensure_ascii=False,indent=2)+"\n"
    if not path.exists() or path.read_text(encoding="utf8")!=encoded:
        temporary=path.with_suffix(".json.tmp")
        temporary.write_text(encoded,encoding="utf8")
        temporary.replace(path)
    assert json.loads(path.read_text(encoding="utf8"))==data
ue.log(f"VERIFIED_BOARD_EXPORT {len(boards)}")
