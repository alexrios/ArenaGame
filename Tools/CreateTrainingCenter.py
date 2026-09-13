"""Create the player-facing solo range through Unreal Python/MCP, with PIE stopped.
Updates only its own TC_ actors in L_TrainingCenter; does not rebuild QA fixture maps.
Requires the previously generated /Game/Arena/Modern reference materials/module.
"""
import json, os, shutil, sys
import unreal
P=unreal.Paths.project_dir()
OUT=os.path.join(P,'Saved/TrainingCenter')
os.makedirs(OUT,exist_ok=True)
sys.path.insert(0,os.path.join(P,'Tools'))
from RepairStrictVisualAssets import require_editor_idle
from RepairVisualPresentation import lighting
EAL=unreal.EditorAssetLibrary
EAS=unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
LES=unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
MAP='/Game/Arena/Maps/L_TrainingCenter'

def build():
    require_editor_idle()
    existing=EAL.does_asset_exist(MAP)
    if existing:
        src=os.path.join(P,'Content/Arena/Maps/L_TrainingCenter.umap')
        dst=os.path.join(OUT,'L_TrainingCenter.before.umap')
        if not os.path.exists(dst):shutil.copy2(src,dst)
        assert LES.load_level(MAP)
    else:assert LES.new_level(MAP)
    actors={a.get_actor_label():a for a in EAS.get_all_level_actors()}
    owned=set()
    def actor(cls,label,pos,yaw=0,pitch=0):
        label='TC_'+label;owned.add(label)
        a=actors.get(label)
        if a is None:a=EAS.spawn_actor_from_class(cls,unreal.Vector(*pos));a.set_actor_label(label)
        assert isinstance(a,cls),label
        a.set_actor_location(unreal.Vector(*pos),False,False)
        a.set_actor_rotation(unreal.Rotator(pitch=pitch,yaw=yaw,roll=0),False)
        return a
    cube=unreal.load_asset('/Engine/BasicShapes/Cube')
    bevel=unreal.load_asset('/Game/Arena/Modern/Architecture/SM_BevelModule')
    mats={k:unreal.load_asset('/Game/Arena/Modern/Materials/M_'+v) for k,v in {
        'Floor':'PanelFloor','Dark':'Graphite','Alloy':'CeramicAlloy',
        'Cyan':'CF_IceLight','Amber':'CF_AmberLight','Violet':'CF_VioletLight'}.items()}
    assert cube and bevel and all(mats.values()),'Run the modernization generators first'
    from TrainingSurfaceMaterials import materials
    mats.update(materials())
    text_path='/Game/Arena/Modern/Materials/M_TrainingText'
    text_mat=unreal.load_asset(text_path) if EAL.does_asset_exist(text_path) else EAL.duplicate_asset('/Engine/EngineMaterials/DefaultTextMaterialOpaque',text_path)
    assert text_mat
    mel=unreal.MaterialEditingLibrary
    text_mat.set_editor_property('shading_model',unreal.MaterialShadingModel.MSM_UNLIT)
    color=mel.get_material_property_input_node(text_mat,unreal.MaterialProperty.MP_BASE_COLOR)
    assert color and mel.connect_material_property(color,'',unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    mel.recompile_material(text_mat);assert EAL.save_loaded_asset(text_mat)
    batches={}
    def detail(pos,size,mat):batches.setdefault(mat,[]).append((pos,size))
    def box(label,pos,size,mat='Dark'):
        a=actor(unreal.StaticMeshActor,label,pos);a.set_actor_scale3d(unreal.Vector(*(v/100 for v in size)))
        c=a.static_mesh_component;c.set_static_mesh(cube);c.set_material(0,mats[mat])
        c.set_collision_profile_name('BlockAll');c.set_collision_enabled(unreal.CollisionEnabled.QUERY_AND_PHYSICS)
        return a
    def sign(label,text,pos,size=30,yaw=180):
        a=actor(unreal.TextRenderActor,label,pos,yaw)
        c=a.get_component_by_class(unreal.TextRenderComponent);c.set_text(text);c.set_world_size(size)
        c.set_horizontal_alignment(unreal.HorizTextAligment.EHTA_CENTER)
        c.set_text_render_color(unreal.Color(r=205,g=235,b=240,a=255));c.set_cast_shadow(False);c.set_text_material(text_mat)
        c.set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION)
        return a
    box('Floor',(1700,0,-50),(6400,4800,100),'Floor')
    box('Backstop',(4600,0,270),(100,4800,540))
    box('RearWall',(-1500,0,200),(100,4800,400))
    for side in (-1,1):
        box('SideWall_'+str(side),(1550,side*2400,180),(6100,100,360))
        for x in (-1300,0,2250,4450):
            box('Column_'+str(side)+'_'+str(x),(x,side*2320,310),(100,110,620),'Alloy')
        detail((1600,side*2300,.4),(5900,12,.6),'Cyan')
        detail((4547,side*1500,410),(3,700,12),'Cyan')
    for x in (-1300,2250,4450):box('Beam_'+str(x),(x,0,630),(100,4800,65),'Alloy')
    # Keep the welcome sign in front of the lane headers, visible from spawn.
    box('WelcomeBoard',(0,0,405),(40,2100,160))
    detail((-23,0,484),(4,2100,8),'Cyan')
    sign('Title','TRAINING CENTER',(-26,0,428),58)
    sign('Subtitle','ALL 8 WEAPONS  /  NO TIME LIMIT  /  NO BOTS',(-26,0,375),23)
    sign('Entry','FULL LOADOUT  /  AUTO SUPPLIES',(-1446,0,265),44,yaw=0)
    sign('EntryHelp','Choose your weapon with the mouse wheel or your configured controls.\nEsc opens the menu. Reset Training starts a fresh session.',(-1446,0,170),23,yaw=0)
    start=actor(unreal.PlayerStart,'PlayerStart',(-1050,0,100))
    start.set_editor_property('player_start_tag','TrainingPlayer')
    # Inspectable weapon displays, below eye height and away from the firing line.
    weapons=('Gauntlet','Machinegun','Shotgun','GrenadeLauncher','RocketLauncher','LightningGun','Railgun','PlasmaGun')
    weapon_labels=('GAUNTLET','MACHINEGUN','SHOTGUN','GRENADE LAUNCHER','ROCKET LAUNCHER','LIGHTNING GUN','RAILGUN','PLASMA GUN')
    for i,name in enumerate(weapons):
        y=-1750+i*500
        detail((-680,y,38),(110,180,76),'Dark')
        detail((-680,y,78),(120,190,6),'Alloy')
        detail((-680,y,82),(94,164,2),'Rubber')
        detail((-742,y,77),(3,185,3),'Cyan')
        mesh=unreal.load_asset('/Game/Arena/OA/Weapons/SM_W_'+name);assert mesh,name
        a=actor(unreal.StaticMeshActor,'Display_'+name,(-680,y,115),90)
        c=a.static_mesh_component;c.set_static_mesh(mesh);c.set_collision_profile_name('NoCollision');c.set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION)
        sign('WeaponLabel_'+name,str(i+1)+' / '+weapon_labels[i],(-743,y,60),12)
    # Five distinct lanes: approach for melee, short/long aim, tracking and splash.
    lanes=[('CLOSE / MELEE',-1800,500,'sarge',0,'Cyan'),('PRECISION',-900,1400,'major',0,'Cyan'),
           ('LONG RANGE',0,3000,'smarine',0,'Cyan'),('TRACKING',900,2000,'sarge',300,'Violet'),
           ('SPLASH / LEAD',1800,3000,'major',220,'Amber')]
    for i,(name,y,x,model,track,color) in enumerate(lanes):
        detail((0,y,.45),(14,730,.7),color)
        box('LaneHeader_'+str(i),(0,y,243),(40,790,90))
        post_height=485 if i==2 else 260
        for side in (-1,1):box('LanePost_'+str(i)+'_'+str(side),(0,y+side*385,post_height/2),(40,32,post_height),'Alloy')
        for mark in range(500,4001,500):detail((mark,y,.4),(8,90,.6),color)
        pad_width=700 if track else 240
        detail((x,y,.5),(240,pad_width,.8),'Rubber')
        for side in (-1,1):
            detail((x+side*119,y,1.0),(3,pad_width,1),color)
            detail((x,y+side*(pad_width/2-1),1.0),(240,3,1),color)
        target=actor(unreal.ArenaTrainingTarget,'Target_'+str(i),(x,y,88),180)
        target.get_editor_property('status_text').set_text_material(text_mat)
        target.set_editor_property('target_name',name.split(' / ')[0]);target.set_editor_property('model_name',model)
        target.set_editor_property('track_offset',unreal.Vector(0,track,0));target.set_editor_property('track_period',4.5 if i==3 else 3.5)
        sign('Lane_'+str(i),str(i+1).zfill(2)+' / '+name,(-35,y,250),26)
        sign('Distance_'+str(i),str(x//100)+' m from line',(-35,y,213),18)
    # Low lane boundaries show distance while leaving target silhouettes clear.
    for y in (-1350,-450,450,1350):
        box('Divider_'+str(y),(2550,y,42),(3700,36,84))
        detail((2550,y,86),(3700,42,5),'Alloy')
    # Last lane has real cover for splash occlusion and a ledge for rocket jumps.
    box('SplashCover',(2450,2090,100),(70,220,200),'Alloy')
    box('SplashLedge',(3900,1800,125),(550,650,250),'Floor')
    detail((3900,1800,251),(530,630,1),'Amber')
    sign('SplashHelp','BOUNCE SHOTS  /  ROCKET JUMPS',(4546,1800,290),22)
    # Low-cost modular finish: inset panels, edge trims and visible strip fixtures.
    # All added pieces use existing no-collision instance batches.
    for side in (-1,1):
        detail((1550,side*2348,42),(6000,6,68),'Dark')
        detail((1550,side*2343,81),(6000,5,5),'Alloy')
        for x in (-1300,0,2250,4450):
            detail((x-51,side*2320,315),(3,72,470),'Dark')
            detail((x-54,side*2320,315),(3,10,430),'Cyan')
            for z in (55,575):detail((x-52,side*2320,z),(5,114,28),'Dark')
    for x in (-1300,2250,4450):
        for side in (-1,1):
            y=side*1400
            detail((x,y,592),(70,680,18),'Dark')
            detail((x,y,581),(30,620,4),'Warm')
            a=actor(unreal.RectLight,'Fixture_'+str(x)+'_'+str(side),(x,y,575),pitch=-90)
            c=a.get_component_by_class(unreal.RectLightComponent)
            c.set_mobility(unreal.ComponentMobility.MOVABLE);c.set_cast_shadows(False)
            c.set_editor_property('intensity_units',unreal.LightUnits.LUMENS);c.set_intensity(1800)
            c.set_light_color(unreal.LinearColor(1,.82,.62,1))
            c.set_editor_property('source_width',620);c.set_editor_property('source_height',30)
            c.set_editor_property('attenuation_radius',1200)
            c.set_editor_property('max_draw_distance',4800);c.set_editor_property('max_distance_fade_range',500)
    # Visible backstop tiles and acoustic-looking ribs provide depth without clutter.
    for y in range(-2100,2101,300):
        detail((4547,y,150),(8,245,240),'Alloy')
        detail((4539,y,150),(8,160,170),'Dark')
    for mat,entries in batches.items():
        a=actor(unreal.ArenaDecorationBatch,'Details_'+mat,(0,0,0));c=a.get_editor_property('instances')
        c.set_static_mesh(bevel);c.set_material(0,mats[mat])
        for i,(pos,size) in enumerate(entries):
            t=unreal.Transform(location=unreal.Vector(*pos),scale=unreal.Vector(*(v/100 for v in size)))
            if i<c.get_instance_count():assert c.update_instance_transform(i,t,False,i==len(entries)-1,True)
            else:c.add_instance(t,False)
        while c.get_instance_count()>len(entries):assert c.remove_instance(c.get_instance_count()-1)
    reflection=actor(unreal.BoxReflectionCapture,'Reflections',(1550,0,300))
    reflection.set_actor_scale3d(unreal.Vector(3200,2400,700))
    reflection.capture_component.set_editor_property('box_transition_distance',200)
    reflection.capture_component.set_editor_property('runtime_capture',False)
    kill=actor(unreal.ArenaHurtVolume,'VoidReturn',(1700,0,-650))
    kill.set_actor_scale3d(unreal.Vector(300,300,2));kill.set_editor_property('instant_kill',True)
    for a in EAS.get_all_level_actors():
        if a.get_actor_label().startswith('TC_') and a.get_actor_label() not in owned:EAS.destroy_actor(a)
    lighting()
    for a in EAS.get_all_level_actors():
        if isinstance(a,unreal.DirectionalLight):
            a.set_actor_rotation(unreal.Rotator(pitch=-45,yaw=30,roll=0),False)
            c=a.get_component_by_class(unreal.DirectionalLightComponent)
            c.set_intensity(4.5);c.set_light_color(unreal.LinearColor(1,.9,.78,1))
            c.set_editor_property('light_source_angle',2.0)
        elif isinstance(a,unreal.SkyLight):
            c=a.get_component_by_class(unreal.SkyLightComponent);c.set_intensity(1.7)
            c.set_editor_property('lower_hemisphere_is_black',False)
    world=unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
    world.get_world_settings().set_editor_property('default_game_mode',unreal.ArenaTrainingGameMode)
    assert LES.save_current_level()
    # The menu opens this map by name. Explicit cook ownership keeps it available
    # even when packaging a selected map set instead of using CookAll.
    label_path='/Game/Arena/Training/PAL_TrainingCenter'
    if EAL.does_asset_exist(label_path):label=unreal.load_asset(label_path)
    else:
        factory=unreal.DataAssetFactory();factory.set_editor_property('data_asset_class',unreal.PrimaryAssetLabel)
        label=unreal.AssetToolsHelpers.get_asset_tools().create_asset('PAL_TrainingCenter','/Game/Arena/Training',unreal.PrimaryAssetLabel,factory)
    assert label
    label.set_editor_property('explicit_assets',[world]+[unreal.load_asset('/Game/Arena/OA/Players/'+m+'/PMD_'+m) for m in ('sarge','major','smarine')])
    rules=label.get_editor_property('rules');rules.set_editor_property('cook_rule',unreal.PrimaryAssetCookRule.ALWAYS_COOK)
    label.set_editor_property('rules',rules);assert EAL.save_loaded_asset(label)
    report={'map':MAP,'actors':sorted(owned),'targets':len(lanes),'weapons':len(weapons),'batches':{m:len(v) for m,v in batches.items()},'mode':'ArenaTrainingGameMode','cook_label':label_path}
    with open(os.path.join(OUT,'assets.json'),'w') as f:json.dump(report,f,indent=2)
    print('TRAINING_CENTER_SAVED',report)
    return report
if __name__=='__main__':build()
