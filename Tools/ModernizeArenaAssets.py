"""Reproducible modern reference: Sarge rig, two weapon finishes and CTF presentation.
Run after fit_sarge_skeleton.py and blender_prepare_modern_assets.py, from Unreal Python.
Existing gameplay transforms and collision profiles are asserted unchanged.
"""
import json, os, shutil, sys
import unreal
P=unreal.Paths.project_dir()
OUT=os.path.join(P,'Saved/Modernization')
sys.path.insert(0,os.path.join(P,'Tools'))
from RepairVisualPresentation import expression, constant, vector, connect, spawn, lighting
from RepairStrictVisualAssets import gameplay_snapshot, require_editor_idle
EAL=unreal.EditorAssetLibrary
MEL=unreal.MaterialEditingLibrary
TOOLS=unreal.AssetToolsHelpers.get_asset_tools()
EAS=unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
LES=unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
DEST='/Game/Arena/Modern'

def backup(package,ext='.uasset'):
    rel=package.split('.')[0].replace('/Game/','Content/',1)+ext
    src=os.path.join(P,rel); dst=os.path.join(OUT,'asset_before',rel)
    if os.path.isfile(src) and not os.path.isfile(dst):
        os.makedirs(os.path.dirname(dst),exist_ok=True);shutil.copy2(src,dst)

def import_mesh(filename,dest,name,skeletal=False):
    task=unreal.AssetImportTask()
    task.filename=os.path.join(OUT,filename);task.destination_path=dest;task.destination_name=name
    task.automated=True;task.save=True;task.replace_existing=True
    pipe=unreal.InterchangeGenericAssetsPipeline()
    pipe.mesh_pipeline.import_static_meshes=not skeletal
    pipe.mesh_pipeline.import_skeletal_meshes=skeletal
    pipe.mesh_pipeline.import_morph_targets=False
    pipe.material_pipeline.import_materials=False
    pipe.material_pipeline.texture_pipeline.import_textures=False
    pipe.animation_pipeline.import_animations=skeletal
    stack=unreal.InterchangePipelineStackOverride();stack.add_pipeline(pipe);task.options=stack
    TOOLS.import_asset_tasks([task]);assert task.imported_object_paths,filename
    return unreal.load_asset(dest+'/'+name)

def material(name,color,metal=0,rough=.65,glow=0,panels=False):
    path=DEST+'/Materials/M_'+name
    mat=unreal.load_asset(path) if EAL.does_asset_exist(path) else TOOLS.create_asset('M_'+name,DEST+'/Materials',unreal.Material,unreal.MaterialFactoryNew())
    MEL.delete_all_material_expressions(mat)
    mat.set_editor_property('used_with_instanced_static_meshes',True)
    base=vector(mat,color)
    if panels:
        mask=expression(mat,unreal.MaterialExpressionCustom)
        inputs=[]
        for name in ('P','N'):
            entry=unreal.CustomInput();entry.set_editor_property('input_name',name);inputs.append(entry)
        mask.set_editor_property('inputs',inputs)
        mask.set_editor_property('output_type',unreal.CustomMaterialOutputType.CMOT_FLOAT1)
        mask.set_editor_property('code','float3 n=abs(N); float2 uv=n.z>n.x && n.z>n.y ? P.xy : n.x>n.y ? P.yz : P.xz; float2 q=abs(frac(uv/400.0+0.5)-0.5)*400.0; float d=min(q.x,q.y); float aa=max(fwidth(d),0.7); return smoothstep(2.0-aa,2.0+aa,d);')
        connect(expression(mat,unreal.MaterialExpressionWorldPosition),'',mask,'P')
        connect(expression(mat,unreal.MaterialExpressionVertexNormalWS),'',mask,'N')
        result=expression(mat,unreal.MaterialExpressionLinearInterpolate)
        connect(vector(mat,tuple(c*.35 for c in color)),'',result,'A');connect(base,'',result,'B');connect(mask,'',result,'Alpha')
        base=result
    MEL.connect_material_property(base,'',unreal.MaterialProperty.MP_BASE_COLOR)
    MEL.connect_material_property(constant(mat,rough),'',unreal.MaterialProperty.MP_ROUGHNESS)
    MEL.connect_material_property(constant(mat,metal),'',unreal.MaterialProperty.MP_METALLIC)
    if glow:
        MEL.connect_material_property(vector(mat,tuple(c*glow for c in color)),'',unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    MEL.layout_material_expressions(mat);MEL.recompile_material(mat);assert EAL.save_loaded_asset(mat)
    return mat

def finish_copy(source,name,metal,rough):
    path=DEST+'/Materials/M_'+name
    mat=unreal.load_asset(path) if EAL.does_asset_exist(path) else EAL.duplicate_asset(source,path)
    assert isinstance(mat,unreal.Material),source
    MEL.set_material_usage(mat,unreal.MaterialUsage.MATUSAGE_NANITE)
    if name.startswith('Sarge_'):MEL.set_material_usage(mat,unreal.MaterialUsage.MATUSAGE_SKELETAL_MESH)
    # Reconnect existing scalar nodes on re-run rather than accumulating orphan nodes.
    for prop,value in [(unreal.MaterialProperty.MP_METALLIC,metal),(unreal.MaterialProperty.MP_ROUGHNESS,rough)]:
        node=MEL.get_material_property_input_node(mat,prop)
        if not isinstance(node,unreal.MaterialExpressionConstant): node=constant(mat,value)
        node.r=value;MEL.connect_material_property(node,'',prop)
    MEL.recompile_material(mat);assert EAL.save_loaded_asset(mat)
    return mat

def character():
    require_editor_idle()
    dest=DEST+'/Characters/Sarge'
    rig=import_mesh('sarge_rig.gltf',dest,'SK_Sarge_Rig',True)
    path='/Game/Arena/OA/Players/Sarge/PMD_Sarge';backup(path)
    model=unreal.load_asset(path);variants=list(model.get_editor_property('skins'))
    for variant in variants:
        for part in ('lower','upper','head'):
            original=list(variant.get_editor_property(part+'_materials'))
            mats=[finish_copy(m.get_path_name(),'Sarge_'+str(variant.get_editor_property('variant'))+'_'+part+'_'+str(i),.08,.61) for i,m in enumerate(original)]
            variant.set_editor_property(part+'_materials',mats)
    model.set_editor_property('skins',variants)
    model.set_editor_property('rigged_mesh',rig)
    from md3_lib import read_md3
    lower=read_md3(os.path.join(P,'Saved/OpenArena/assets/models/players/sarge/lower.md3'))
    soles=[min(v[2] for s in lower['surfaces'] for v in s['frame_verts'][f])*3.125 for f in range(lower['num_frames'])]
    model.set_editor_property('rig_foot_heights',soles)
    model.set_editor_property('rig_ground_offset',-88-soles[171])
    model.set_editor_property('lower_bone_animation',unreal.load_asset(dest+'/SK_Sarge_RigA_Sarge_Lower'))
    model.set_editor_property('upper_bone_animation',unreal.load_asset(dest+'/SK_Sarge_RigA_Sarge_Upper'))
    default=next(v for v in variants if str(v.get_editor_property('variant'))=='default')
    slots=list(rig.materials)
    mats=sum((list(default.get_editor_property(p+'_materials')) for p in ('lower','upper','head')),[])
    assert len(slots)==len(mats),(len(slots),len(mats))
    for slot,mat in zip(slots,mats):slot.material_interface=mat
    rig.set_editor_property('materials',slots)
    assert EAL.save_loaded_asset(rig);assert EAL.save_loaded_asset(model)
    print('SARGE_NATIVE_RIG',len(slots),'materials')

def weapons():
    require_editor_idle()
    count=0
    for name in ('Machinegun','Railgun','Barrel/SM_W_MachinegunBarrel'):
        package='/Game/Arena/OA/Weapons/'+(name if '/' in name else 'SM_W_'+name)
        backup(package);mesh=unreal.load_asset(package);slots=list(mesh.static_materials)
        for i,slot in enumerate(slots):
            source=slot.material_interface
            # Preserve sight cutouts, scrolling plasma and additive flash materials.
            key=source.get_name().lower()
            if any(k in key for k in ('sight','scrolly','additive')):continue
            slot.material_interface=finish_copy(source.get_path_name(),'Weapon_'+name.rsplit('/',1)[-1]+'_'+str(i),.55,.34)
            count+=1
        mesh.set_editor_property('static_materials',slots);assert EAL.save_loaded_asset(mesh)
    print('WEAPON_FINISHES',count)

def collision_snapshot():
    data={}
    for a in EAS.get_all_level_actors():
        if a.get_actor_label().startswith('Visual_'):continue
        data[a.get_actor_label()]=[(c.get_name(),str(c.get_collision_profile_name()),str(c.get_collision_enabled())) for c in a.get_components_by_class(unreal.PrimitiveComponent)]
    return data

def ctf():
    require_editor_idle();package='/Game/Arena/Maps/CTF_Face';backup(package,'.umap');assert LES.load_level(package)
    before=gameplay_snapshot();collision=collision_snapshot()
    mats={
     'Floor':material('PanelFloor',(.19,.235,.29),.32,.6,panels=True),
     'Dark':material('Graphite',(.055,.078,.105),.48,.43,panels=True),
     'Alloy':material('CeramicAlloy',(.46,.52,.57),.45,.36),
     'Red':material('TeamRed',(.55,.07,.035),.2,.48),
     'Blue':material('TeamBlue',(.035,.24,.6),.2,.48),
     'Warm':material('WarmFixture',(.9,.7,.43),.05,.5,2),
     'RedGlow':material('RedGuide',(.8,.055,.018),0,.6,1.8),
     'BlueGlow':material('BlueGuide',(.025,.43,.8),0,.6,1.8)}
    module=import_mesh('bevel_module.glb',DEST+'/Architecture','SM_BevelModule')
    # Replace only presentation actors; functional map actors survive unchanged.
    for a in list(EAS.get_all_level_actors()):
        if a.get_actor_label().startswith('Visual_') and not isinstance(a,(unreal.DirectionalLight,unreal.SkyLight,unreal.SkyAtmosphere,unreal.PostProcessVolume)):
            EAS.destroy_actor(a)
    for a in EAS.get_all_level_actors():
        if isinstance(a,unreal.StaticMeshActor) and not a.get_actor_label().startswith('Visual_'):
            label=a.get_actor_label();mat=mats['Red' if 'Red' in label else 'Blue' if 'Blue' in label else 'Floor']
            if 'Cover' in label:mat=mats['Dark']
            a.static_mesh_component.set_material(0,mat)
    def box(label,pos,size,mat,shadow=True):
        a=spawn(unreal.StaticMeshActor,'Modern_'+label,pos);c=a.static_mesh_component
        c.set_static_mesh(module);c.set_material(0,mats[mat]);c.set_collision_profile_name('NoCollision');c.set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION)
        c.set_cast_shadow(shadow);a.set_actor_scale3d(unreal.Vector(*(s/100 for s in size)));return a
    box('Foundation',(0,0,-220),(11980,3980,260),'Dark')
    for y in (-1,1):
        for x in range(-4800,4801,1600):
            box(f'Rib_{x}_{y}',(x,y*1920,-200),(100,130,330),'Alloy')
            box(f'Lane_{x}_{y}',(x,y*2200,51.5),(650,16,2),'Warm',False)
        for x in (-3400,0,3400):
            box(f'Edge_{x}_{y}',(x,y*1992,-28),(900,12,35),'Warm',False)
    for side,team in [(-1,'Red'),(1,'Blue')]:
        glow=team+'Glow'
        box(team+'Under',(side*6340,0,-230),(690,4200,480),'Dark')
        box(team+'Wall',(side*6310,0,600),(180,2800,1150),'Dark')
        box(team+'Panel',(side*6207,0,720),(18,1200,520),team)
        box(team+'Header',(side*6360,0,1370),(300,4200,160),'Alloy')
        box(team+'Lintel',(side*6155,0,1210),(65,2700,65),'Warm')
        for y in (-1,1):
            box(f'{team}Pier{y}',(side*6370,y*1750,510),(430,500,1500),'Alloy')
            box(f'{team}PierInset{y}',(side*6139,y*1750,550),(28,330,890),'Dark')
            box(f'{team}PierGuide{y}',(side*6120,y*1750,570),(14,34,660),glow)
            box(f'{team}Footing{y}',(side*6400,y*1750,-380),(670,700,250),'Dark')
            box(f'{team}Crown{y}',(side*6370,y*1750,1430),(260,270,250),'Dark')
            box(f'{team}BaseLine{y}',(side*5200,y*640,51.5),(1160,18,2),glow,False)
            box(f'{team}BaseTrim{y}',(side*5200,y*740,51.5),(900,46,2),'Alloy',False)
        # A visible team marker sits behind the flag, outside playable collision.
        a=spawn(unreal.TextRenderActor,'Modern_'+team+'Sign',(side*6180,0,700),unreal.Rotator(pitch=0,yaw=0 if side<0 else 180,roll=0))
        c=a.get_component_by_class(unreal.TextRenderComponent);c.set_text('01 / RED' if side<0 else '02 / BLUE');c.set_world_size(120)
        c.set_horizontal_alignment(unreal.HorizTextAligment.EHTA_CENTER);c.set_text_render_color(unreal.Color(r=235,g=235,b=225,a=255))
    for i,(x,y) in enumerate([(0,0),(-1500,800),(-1500,-800),(1500,800),(1500,-800)]):
        box(f'CoverTop{i}',(x,y,251),(280,280,2),'Alloy')
        for sx in (-1,1):box(f'CoverStrip{i}_{sx}',(x+sx*151,y,215),(2,190,12),'Warm',False)
    lighting(False)
    for a in EAS.get_all_level_actors():
        if isinstance(a,unreal.DirectionalLight):
            c=a.get_component_by_class(unreal.DirectionalLightComponent);c.set_intensity(4.5);c.set_light_color(unreal.LinearColor(1,.91,.78,1))
            a.set_actor_rotation(unreal.Rotator(pitch=-42,yaw=-35,roll=0),False)
        elif isinstance(a,unreal.SkyLight):
            c=a.get_component_by_class(unreal.SkyLightComponent);c.set_intensity(1.8);c.set_editor_property('lower_hemisphere_is_black',False)
    assert before==gameplay_snapshot(),'Gameplay actor transforms changed'
    assert collision==collision_snapshot(),'Gameplay collision changed'
    assert LES.save_current_level()
    report={'gameplay_actors_preserved':len(before),'collision_actors_preserved':len(collision),'presentation_actors':sum(a.get_actor_label().startswith('Visual_') for a in EAS.get_all_level_actors())}
    with open(os.path.join(OUT,'ctf_asset_check.json'),'w') as f:json.dump(report,f,indent=2)
    print('CTF_REFERENCE',report)

def support_assets():
    require_editor_idle()
    # Tiny legacy heads do not benefit from Nanite. Disable it so team materials
    # use the same ordinary static-mesh shader path in editor and cooked builds.
    reg=unreal.AssetRegistryHelpers.get_asset_registry();heads=[]
    for data in reg.get_assets_by_path('/Game/Arena/OA/Players',True):
        if str(data.asset_class_path.asset_name)!='StaticMesh':continue
        mesh=data.get_asset();settings=mesh.get_editor_property('nanite_settings')
        if settings.enabled:
            backup(mesh.get_path_name());settings.enabled=False
            mesh.set_editor_property('nanite_settings',settings);assert EAL.save_loaded_asset(mesh)
        heads.append(mesh.get_path_name())
    # Some imported skeletal meshes also retain Nanite render data. Compile every
    # player/team material permutation explicitly; runtime cannot fix a missing
    # usage flag in a cooked build.
    player_materials=[]
    for data in reg.get_assets_by_path('/Game/Arena/OA/Materials',True):
        if str(data.asset_class_path.asset_name)!='Material' or not str(data.asset_name).startswith('M_models_players_'):continue
        mat=data.get_asset();backup(mat.get_path_name())
        MEL.set_material_usage(mat,unreal.MaterialUsage.MATUSAGE_NANITE)
        MEL.recompile_material(mat);assert EAL.save_loaded_asset(mat)
        player_materials.append(mat.get_path_name())
    rows=json.load(open(os.path.join(OUT,'Audio/manifest.json')));imported=[]
    for row in rows:
        dest='/Game/Arena/OA/'+row['folder'];path=dest+'/'+row['name']
        if not EAL.does_asset_exist(path):
            task=unreal.AssetImportTask();task.filename=row['source'];task.destination_path=dest;task.destination_name=row['name']
            task.automated=True;task.save=True;task.replace_existing=False
            TOOLS.import_asset_tasks([task])
        sound=unreal.load_asset(path);assert isinstance(sound,unreal.SoundWave),path
        imported.append(path)
    json.dump({'ordinary_static_heads':heads,'nanite_compatible_player_materials':player_materials,'audio_assets':imported},open(os.path.join(OUT,'support_assets.json'),'w'),indent=2)
    print('SUPPORT_ASSETS',len(heads),len(imported))

if __name__=='__main__':
    character();weapons();ctf();support_assets()
