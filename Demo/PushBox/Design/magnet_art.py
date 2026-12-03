"""Bake the magnetic coupler and its matching inventory silhouette."""
from pathlib import Path

icon=Path(__file__).resolve().parents[3]/"Art/PushBox/Magnet.png"
import sys
if "unreal" not in sys.modules:
    from PIL import Image, ImageDraw
    im=Image.new("RGBA",(512,512))
    d=ImageDraw.Draw(im)
    d.rounded_rectangle((66,46,446,461),132,fill="#ff3867")
    d.rectangle((66,46,446,175),fill="#ecfaff")
    d.rectangle((174,36,338,269),fill=0)
    d.ellipse((174,187,338,351),fill=0)
    for x in (66,339): d.rectangle((x,151,x+107,168),fill="#15263e")
    im.resize((256,256),Image.Resampling.LANCZOS).save(icon)
else:
    import unreal as u
    root="/Game/PushBox/Orbital/"
    task=u.AssetImportTask()
    task.filename=str(icon)
    task.destination_path="/Game/PushBox/Interface"
    task.destination_name="T_Magnet"
    task.automated=task.save=task.replace_existing=True
    u.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    assert u.load_asset("/Game/PushBox/Interface/T_Magnet")
    mesh=u.DynamicMesh()
    prim=u.GeometryScript_Primitives
    mat=u.GeometryScript_Materials
    def method(cls,name):
        return next(getattr(cls,k) for k in dir(cls) if k.replace("_","").lower()==name)
    method(mat,"enablematerialids")(mesh)
    def piece(slot,x,y,z,w,h,d,round=False):
        first=mesh.get_triangle_count()
        t=u.Transform(location=[x,y,z])
        if round: prim.append_cylinder(mesh,u.GeometryScriptPrimitiveOptions(),t,w/2,d,40)
        else: prim.append_box(mesh,u.GeometryScriptPrimitiveOptions(),t,w,h,d)
        assign=method(mat,"settrianglematerialid")
        for i in range(first,mesh.get_triangle_count()): assign(mesh,i,slot)
    piece(0,0,0,-6,58,58,3,True)
    piece(1,0,0,-3,53,53,1,True)
    piece(2,0,-13,-2,34,10,2)
    for x in (-12,12):
        piece(2,x,-2,-2,10,19,2)
        piece(3,x,13,-2,10,9,2)
        for y in (-6,-2,2): piece(0,x,y,0,11,1,0.3)
    for y,w in [(0,5),(5,8),(10,11)]: piece(4,0,y,-2,w,1.5,0.8)
    path=root+"SM_Magnet"
    asset,outcome=u.GeometryScript_NewAssetUtils.create_new_static_mesh_asset_from_mesh(mesh,path,u.GeometryScriptCreateNewStaticMeshAssetOptions())
    assert asset,outcome
    slots=[]
    for name in ["Alloy","Carbon","Ceramic","Core","Signal"]:
        slot=u.StaticMaterial()
        slot.material_slot_name=name
        slot.material_interface=u.load_asset(root+"MI_"+name)
        slots.append(slot)
    asset.set_editor_property("static_materials",slots)
    assert u.EditorAssetLibrary.save_loaded_asset(asset,False)
