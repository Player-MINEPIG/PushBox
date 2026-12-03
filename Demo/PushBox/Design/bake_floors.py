"""Run in UE 5.5 with -ExecutePythonScript. Bake editable rooms from FlightPlans.json."""
import json
from pathlib import Path
import unreal as ue

library = ue.EditorAssetLibrary
levels = ue.get_editor_subsystem(ue.LevelEditorSubsystem)
actors = ue.get_editor_subsystem(ue.EditorActorSubsystem)
editor = ue.get_editor_subsystem(ue.UnrealEditorSubsystem)
root = "/Game/PushBox"
template = root + "/Maps/Floor01_Ignition"
project = Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_dir()))
plans = json.loads((project/"Design/FlightPlans.json").read_text(encoding="utf8"))
original = ue.load_asset(root + "/FirstCampaign")
entries = list(original.get_editor_property("floors"))[:4]
campaign_path = root + "/OrbitalCampaign"
campaign = ue.load_asset(campaign_path) if library.does_asset_exist(campaign_path) else None
if not campaign:
    campaign = library.duplicate_loaded_asset(original, campaign_path)
for entry, name in zip(entries, ("点火", "把底面翻过来", "冰上多一格", "趁还在滑")):
    entry.set_editor_property("caption", name)
    entry.set_editor_property("section", plans[0]["chapter"])

surfaces = {c: ue.load_asset(root+"/Surfaces/"+name) for c, name in
            zip("SE.MI!", ("LiftStart", "LiftExit", "Deck", "Workshop", "Ice", "SpeedBump"))}
specs = [
    ("*", "Beacon", "BEACON", "巡检信标", (.12,.62,.39), "在星标格心停稳点灯。点亮本层全部信标后电梯恢复金色。"),
    ("+", "Toggle", "SWITCH", "换相台", (.46,.76,.025), "每次重新停靠切换一次蓝相和琥珀相。滑过不停不会切换。"),
    ("b", "BlueGate", "BLUE_GATE", "蓝相门 B", (.05,.53,.90), "蓝相时可以进入。门面变暗时会将方块送回上一格。"),
    ("a", "AmberGate", "AMBER_GATE", "琥珀门 A", (.90,.41,.04), "琥珀相时可以进入。可在加号换相台改变门色。"),
    ("x", "Fuse", "FUSE", "熔丝甲板", (.78,.16,.14), "首次进入后封闭。可以正常离开，无法再次进入。重试会复原全部熔丝。"),
    ("1", "RegisterOne", "FIRST", "一号登记台", (.15,.45,.65), "停稳登记。先读一号，二号才可接受登记。"),
    ("2", "RegisterTwo", "SECOND", "二号登记台", (.20,.50,.68), "读过一号后在此停稳。提前经过时可以正常通行。"),
    ("3", "RegisterThree", "THIRD", "三号登记台", (.25,.55,.72), "依次读过一、二号后在此停稳，完成最后一份登记。"),
]
factory = ue.DataAssetFactory()
factory.set_editor_property("data_asset_class", ue.PBSurface)
for token, name, rule, label, tint, description in specs:
    directory = root+"/Surfaces"
    asset = ue.load_asset(directory+"/"+name) if library.does_asset_exist(directory+"/"+name) else None
    if not asset:
        asset = ue.AssetToolsHelpers.get_asset_tools().create_asset(name, directory, ue.PBSurface, factory)
    for key, value in dict(label=label, circuit=getattr(ue.PBCircuit, rule), color=ue.LinearColor(*tint,1),
                           description=description, deck_finish=surfaces["."].get_editor_property("deck_finish")).items():
        asset.set_editor_property(key, value)
    assert library.save_loaded_asset(asset, False)
    surfaces[token] = asset

def bake(plan, path, floor_id, name, hard):
    if library.does_asset_exist(path):
        assert levels.load_level(path)
    else:
        assert levels.new_level_from_template(path, template)
    contents = actors.get_all_level_actors()
    room = next(actor for actor in contents if isinstance(actor, ue.PBRoom))
    for actor in contents:
        if isinstance(actor, ue.PBTile):
            assert actors.destroy_actor(actor)
    room.set_editor_property("floor_id", floor_id)
    room.set_editor_property("title", f'{plan["n"]:02}  {name}')
    room.set_editor_property("hint", plan["hint"])
    room.set_editor_property("hard", hard)
    room.set_editor_property("seal_gyro", plan.get("sealed",False))
    room.set_editor_property("campaign", campaign)
    sockets = set(map(tuple,plan.get("sockets",[])))
    for x, y, token in plan["cells"]:
        tile = actors.spawn_actor_from_class(ue.PBTile, ue.Vector(x*100,y*100,0))
        surface = surfaces["." if token=="R" else token]
        tile.set_editor_property("surface", surface)
        tile.set_editor_property("turn_socket", (x,y) in sockets)
        tile.set_editor_property("roll_contact", token=="R")
        tile.set_actor_label(f"{surface.get_name()} ({x},{y})")
        if token in "SE":
            room.set_editor_property("start_tile" if token == "S" else "exit_tile", tile)
    assert levels.save_current_level()
    return editor.get_editor_world()


# A single bend teaches the roller. The exit itself has no circuit prerequisite.
training = root+"/Maps/Training"
library.make_directory(training)
second_path=training+"/Floor02_Contact"
second=dict(n=2,hint="出口在弯道北侧。沿直道推进，把朝北的翻滚留给最后一格。",
            cells=[(0,0,"S"),(1,0,"."),(2,0,"."),(2,1,"E")])
entries[1].set_editor_property("map",bake(second,second_path,"02_Reorient","把底面翻过来",False))
entries[1].set_editor_property("arrival_grants",[])

for plan in plans:
    n=plan["n"]
    floor_id=f"{n:02}_Orbital"
    chapter=ue.PBChapter()
    chapter.set_editor_property("floor_id",floor_id)
    chapter.set_editor_property("section",plan["chapter"])
    chapter.set_editor_property("caption",plan["title"])
    chapter.set_editor_property("map",bake(plan,root+"/Maps/Floor"+floor_id,floor_id,plan["title"],False))
    entries.append(chapter)

hard_plans=json.loads((project/"Design/HardPlans.json").read_text(encoding="utf8"))
# In the opening bend only the roller can supply the second axis. Later plans
# need a turn at a socket or a jump across a gap. Award on the preceding lift.
first_turn=next(p["n"] for p in plans if "Y" in p["moves"])
first_gap=next(p["n"] for p in plans if any(m.startswith("J") for m in p["moves"]))
rewards={1:ue.PBRoller,first_turn-1:ue.PBGyro,first_gap-1:ue.PBVault}
for n,verb in [(2,"R"),(first_turn,"Y"),(first_gap,"J")]:
    assert next(p["n"] for p in hard_plans if any(m.startswith(verb) for m in p["actions"]))==n
library.make_directory(root+"/Maps/Hard")
for entry, plan in zip(entries,hard_plans):
    n=plan["n"]
    map_path=root+f"/Maps/Hard/Yard{n:02}"
    entry.set_editor_property("hard_map",bake(plan,map_path,entry.get_editor_property("floor_id"),
                                              entry.get_editor_property("caption"),True))
    if n in rewards:
        grant=ue.PBGrant()
        grant.set_editor_property("module",rewards[n])
        entry.set_editor_property("exit_grants",[grant])
    else:
        entry.set_editor_property("exit_grants",[])
assert len(entries)==len(hard_plans)==100
campaign.set_editor_property("floors",entries)
campaign.set_editor_property("surface_library",list(surfaces.values()))
assert library.save_loaded_asset(campaign,False)
ue.log("PUSHBOX_BAKED_100_PAIRS")
