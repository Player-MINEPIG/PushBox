"""Run in UE Python only when chapter metadata or grants change."""
import json
import runpy
from pathlib import Path
import unreal as ue

root = Path(__file__).resolve().parent
schema = runpy.run_path(str(root/"export_boards.py"))
rows = json.loads((root/"Course.json").read_text(encoding="utf8"))
schema["export"](rows,check=True)
campaign = ue.load_asset("/Game/PushBox/Campaign/PairedCampaign")
entries = list(campaign.get_editor_property("floors"))
while len(entries)<len(rows):
    entry=ue.PBChapter()
    entry.set_editor_property("floor_id",schema["floor_id"](len(entries)+1))
    entries.append(entry)
for entry,row in zip(entries,rows,strict=True):
    n = row["n"]
    assert str(entry.get_editor_property("floor_id")) == schema["floor_id"](n)
    for key,value in dict(caption=row["title"],lesson=row["lesson"],section=row["chapter"]).items():
        entry.set_editor_property(key,value)
    grants = []
    if n in schema["REWARDS"]:
        grant = ue.PBGrant()
        grant.set_editor_property("module",getattr(ue,"PB"+schema["REWARDS"][n]))
        grants.append(grant)
    entry.set_editor_property("exit_grants",grants)
campaign.set_editor_property("floors",entries)
assert ue.EditorAssetLibrary.save_loaded_asset(campaign,False)
ue.log(f"Updated {len(entries)} chapters")
