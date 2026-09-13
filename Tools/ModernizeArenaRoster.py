"""Import gated native rigs without changing original skins, geometry or legacy fallback.
Run fit_player_skeleton.py for each model first, then import_one(name) through Unreal Python.
"""
import unreal,os,json,shutil,sys
P=unreal.Paths.project_dir()
OUT=os.path.join(P,'Saved/ModernizationRoster')
sys.path.insert(0,os.path.join(P,'Tools'))
from md3_lib import read_md3
from RepairStrictVisualAssets import require_editor_idle
EAL=unreal.EditorAssetLibrary
MODELS=['angelyss','major','gargoyle','kyonshi','liz','neko','beret','assassin','smarine','sorceress']

def import_one(key):
    require_editor_idle();assert key in MODELS
    name=key.capitalize();folder=os.path.join(OUT,name)
    report=json.load(open(os.path.join(folder,key+'_rig_report.json')))
    for part,row in report['parts'].items():
        assert row['p95_cm']<=1.0 and row['max_cm']<=8.0,(key,part,row)
    model_path='/Game/Arena/OA/Players/'+name+'/PMD_'+name
    model=unreal.load_asset(model_path);assert model
    dest='/Game/Arena/Modern/Characters/'+name;mesh_name='SK_'+name+'_Rig'
    task=unreal.AssetImportTask();task.filename=os.path.join(folder,key+'_rig.gltf')
    task.destination_path=dest;task.destination_name=mesh_name
    task.automated=True;task.save=True;task.replace_existing=True
    pipe=unreal.InterchangeGenericAssetsPipeline()
    pipe.mesh_pipeline.import_static_meshes=False;pipe.mesh_pipeline.import_skeletal_meshes=True
    pipe.mesh_pipeline.import_morph_targets=False;pipe.material_pipeline.import_materials=False
    pipe.material_pipeline.texture_pipeline.import_textures=False;pipe.animation_pipeline.import_animations=True
    stack=unreal.InterchangePipelineStackOverride();stack.add_pipeline(pipe);task.options=stack
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    assert task.imported_object_paths,key
    mesh=unreal.load_asset(dest+'/'+mesh_name)
    lower=unreal.load_asset(dest+'/'+mesh_name+'A_'+name+'_Lower')
    upper=unreal.load_asset(dest+'/'+mesh_name+'A_'+name+'_Upper')
    assert mesh and lower and upper,key
    variants=list(model.get_editor_property('skins'));slots=list(mesh.materials)
    expected=[]
    for part in ('lower','upper','head'):
        expected += list(dict.fromkeys(part+'_'+s for s in report['surfaces'][part]))
    assert [str(s.material_slot_name) for s in slots]==expected,([str(s.material_slot_name) for s in slots],expected)
    for variant in variants:
        mats=sum((list(variant.get_editor_property(p+'_materials')) for p in ('lower','upper','head')),[])
        assert len(mats)==len(slots) and all(mats),(key,str(variant.get_editor_property('variant')))
    default=next(v for v in variants if str(v.get_editor_property('variant'))=='default')
    mats=sum((list(default.get_editor_property(p+'_materials')) for p in ('lower','upper','head')),[])
    for slot,material in zip(slots,mats):slot.material_interface=material
    mesh.set_editor_property('materials',slots)
    # Opaque recovery copy: all asset inspection uses Unreal's API.
    rel=model_path.replace('/Game/','Content/',1)+'.uasset'
    backup=os.path.join(OUT,'asset_before',rel)
    if not os.path.exists(backup):
        os.makedirs(os.path.dirname(backup),exist_ok=True);shutil.copy2(os.path.join(P,rel),backup)
    md3=read_md3(os.path.join(P,'Saved/OpenArena/assets/models/players',key,'lower.md3'))
    soles=[min(v[2] for s in md3['surfaces'] for v in s['frame_verts'][f])*3.125 for f in range(md3['num_frames'])]
    model.set_editor_property('rigged_mesh',mesh);model.set_editor_property('lower_bone_animation',lower);model.set_editor_property('upper_bone_animation',upper)
    model.set_editor_property('rig_foot_heights',soles);model.set_editor_property('rig_ground_offset',-88-soles[report['rest_frames']['lower']])
    assert EAL.save_loaded_asset(mesh);assert EAL.save_loaded_asset(model)
    result={'model':key,'bones':report['bones'],'slots':expected,'variants':[str(v.get_editor_property('variant')) for v in variants],'mesh':mesh.get_path_name(),'lower':lower.get_path_name(),'upper':upper.get_path_name()}
    json.dump(result,open(os.path.join(folder,'import_check.json'),'w'),indent=2)
    print('ROSTER_IMPORTED',json.dumps(result))
    return result


def ensure_compatibility():
    require_editor_idle()
    # Finish copies can predate the explicit Nanite usage fix on the OA originals.
    # Compile these variants too so the legacy Sarge head never falls back to grey.
    for variant in ('default','red','blue'):
        for part in ('lower','upper','head'):
            path='/Game/Arena/Modern/Materials/M_Sarge_'+variant+'_'+part+'_0'
            material=unreal.load_asset(path);assert material,path
            rel=path.replace('/Game/','Content/',1)+'.uasset';backup=os.path.join(OUT,'asset_before',rel)
            if not os.path.exists(backup):
                os.makedirs(os.path.dirname(backup),exist_ok=True);shutil.copy2(os.path.join(P,rel),backup)
            unreal.MaterialEditingLibrary.set_material_usage(material,unreal.MaterialUsage.MATUSAGE_NANITE)
            unreal.MaterialEditingLibrary.set_material_usage(material,unreal.MaterialUsage.MATUSAGE_SKELETAL_MESH)
            unreal.MaterialEditingLibrary.recompile_material(material);assert EAL.save_loaded_asset(material)
    print('ROSTER_COMPATIBILITY_MATERIALS',9)

if __name__=='__main__':
    ensure_compatibility()
    for model in MODELS:import_one(model)
