"""Run with the UE Python commandlet after generating Course.json."""
import json
import os
import runpy
from pathlib import Path
import unreal as ue

root = "/Game/PushBox"
assets = ue.EditorAssetLibrary
levels = ue.get_editor_subsystem(ue.LevelEditorSubsystem)
actors = ue.get_editor_subsystem(ue.EditorActorSubsystem)
editor = ue.get_editor_subsystem(ue.UnrealEditorSubsystem)
rows = json.loads(Path(__file__).with_name("Course.json").read_text(encoding="utf8"))
selected={int(n) for n in os.getenv("PB_BAKE_FLOORS","").split()}
hard_only=os.getenv("PB_BAKE_HARD_ONLY")=="1"
if hard_only and not selected: raise ValueError("Select existing floors for a hard-only rebuild")
original = ue.load_asset(root+"/OrbitalCampaign")
entries = list(original.get_editor_property("floors"))[:len(rows)]
directory = root+"/Maps/Paired"
assets.make_directory(directory)
assets.make_directory(root+"/Campaign")
path = root+"/Campaign/PairedCampaign"
campaign = ue.load_asset(path) if assets.does_asset_exist(path) else assets.duplicate_loaded_asset(original,path)
surfaces = {k:ue.load_asset(root+"/Surfaces/"+name) for k,name in zip(
    "SE.MI!*+bax", "LiftStart LiftExit Deck Workshop Ice SpeedBump Beacon Toggle BlueGate AmberGate Fuse".split())}


special = [
    ("A","Anchor","磁锚","磁引器可以隔空牵引至此。沿安装方向遇到的第一块地板必须是磁锚。",(.88,.035,.19),4.5),
    ("C","Reverse","逆时针转座","自带反向转座。回转盘贴地时东转北，每次进格可转一次。",(.39,.10,.51),4.5),
    ("~","Glide","速滑道","滑行阻力比冰面更低。提前寻找能停稳的地块。",(.025,.41,.59),.25),
    ("B","Brake","制动台","从速滑道冲入也会在格心停稳。停稳后可正常离开。",(.065,.23,.27),4.5)]
library=list(campaign.get_editor_property("surface_library"))
for token,name,label,desc,color,friction in special:
    target=root+"/Surfaces/"+name
    obj=ue.load_asset(target) if assets.does_asset_exist(target) else assets.duplicate_loaded_asset(surfaces["."],target)
    if selected:
        surfaces[token]=obj
        continue
    for key,value in dict(label=label,description=desc,color=ue.LinearColor(*color,1),friction=friction,
                          trait=getattr(ue.PBDeckTrait,name.upper())).items():
        obj.set_editor_property(key,value)
    if not selected: assert assets.save_loaded_asset(obj,False)
    surfaces[token]=obj
    if obj not in library: library.append(obj)
if not hard_only: campaign.set_editor_property("surface_library",library)
switch = surfaces["+"]
if not selected:
    switch.set_editor_property("color",ue.LinearColor(.46,.76,.025,1))
    switch.set_editor_property("description","每次重新停靠切换一次蓝相和琥珀相。滑过不停不会切换。")
    assert assets.save_loaded_asset(switch,False)


def build(row, entry, hard):
    plan = row["hard" if hard else "normal"]
    name = ("Hard" if hard else "Normal")+f'{row["n"]:02}'
    path = directory+"/"+name
    if assets.does_asset_exist(path):
        assert levels.load_level(path)
    else:
        assert levels.new_level_from_template(path,root+"/Maps/Floor01_Ignition")
    contents = actors.get_all_level_actors()
    room = next(a for a in contents if isinstance(a,ue.PBRoom))
    for actor in contents:
        if isinstance(actor,ue.PBTile):
            assert actors.destroy_actor(actor)
    room.set_editor_property("floor_id",entry.get_editor_property("floor_id"))
    room.set_editor_property("campaign",campaign)
    room.set_editor_property("hard",hard)
    room.set_editor_property("seal_gyro",False)
    room.set_editor_property("title",f'{row["n"]:02}  {row["title"]}')
    room.set_editor_property("hint",plan.get("hint",row["focus"]+("\n"+row["extra"] if hard else "")))
    for x,y,token in plan["cells"]:
        tile = actors.spawn_actor_from_class(ue.PBTile,ue.Vector(100*x,100*y,0))
        surface=surfaces["+" if token=="r" else token]
        tile.set_editor_property("surface",surface)
        tile.set_editor_property("roll_contact",token=="r")
        tile.set_editor_property("turn_socket",[x,y] in plan["sockets"])
        tile.set_actor_label(f"{surface.get_name()} ({x},{y})")
        if token in "SE":
            room.set_editor_property("start_tile" if token=="S" else "exit_tile",tile)
    assert levels.save_current_level()
    return editor.get_editor_world()


rewards = {3:ue.PBRoller,6:ue.PBGyro,16:ue.PBVault,19:ue.PBMagnet}
if selected:
    entries=list(campaign.get_editor_property("floors"))
    assert selected <= {row["n"] for row in rows}
for row,entry in zip(rows,entries,strict=True):
    n = row["n"]
    if selected and n not in selected: continue
    if hard_only:
        assert entry.get_editor_property("caption")==row["title"]
        build(row,entry,True)
        continue
    entry.set_editor_property("caption",row["title"])
    entry.set_editor_property("lesson",row["lesson"])
    entry.set_editor_property("section",row["chapter"])
    grants = []
    if n in rewards:
        grant = ue.PBGrant()
        grant.set_editor_property("module",rewards[n])
        grants.append(grant)
    entry.set_editor_property("exit_grants",grants)
    if n>1:
        entry.set_editor_property("map",build(row,entry,False))
    entry.set_editor_property("hard_map",build(row,entry,True))
if not hard_only:
    campaign.set_editor_property("floors",entries)
    assert assets.save_loaded_asset(campaign,False)
ue.log(f"PAIRED_COURSE_SAVED {len(entries)}")
runpy.run_path(str(Path(__file__).with_name("export_boards.py")))
