"""Extend the verified material language to Crossfire and the weapon library.
Run through Unreal Python with PIE stopped, after ModernizeArenaAssets.py.
Only presentation changes; every gameplay transform, component collision and
weapon socket is checked before saving. Backups/evidence: Saved/ModernizationWorld.
"""
import json, math, os, shutil, sys
import unreal
P=unreal.Paths.project_dir()
OUT=os.path.join(P,'Saved/ModernizationWorld')
os.makedirs(OUT,exist_ok=True)
sys.path.insert(0,os.path.join(P,'Tools'))
from RepairStrictVisualAssets import require_editor_idle, gameplay_snapshot
from RepairVisualPresentation import spawn, constant, vector
from ModernizeArenaAssets import collision_snapshot, finish_copy
EAL=unreal.EditorAssetLibrary
MEL=unreal.MaterialEditingLibrary
EAS=unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
LES=unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
DEST='/Game/Arena/Modern'

def backup(package,extension='.uasset'):
    relative=package.split('.')[0].replace('/Game/','Content/',1)+extension
    source=os.path.join(P,relative);target=os.path.join(OUT,'asset_before',relative)
    if os.path.isfile(source) and not os.path.exists(target):
        os.makedirs(os.path.dirname(target),exist_ok=True);shutil.copy2(source,target)
        print('BACKUP:',package)

def save_report(name,value):
    with open(os.path.join(OUT,name+'.json'),'w') as f:json.dump(value,f,indent=2)

def vec(v):return [v.x,v.y,v.z]

def weapon_shape(mesh):
    bounds=mesh.get_bounds()
    sockets={}
    for name in ('tag_weapon','tag_barrel','tag_flash'):
        socket=mesh.find_socket(name)
        if socket:sockets[name]=[vec(socket.relative_location),[socket.relative_rotation.pitch,socket.relative_rotation.yaw,socket.relative_rotation.roll],vec(socket.relative_scale)]
    return {'bounds':[vec(bounds.origin),vec(bounds.box_extent),bounds.sphere_radius],
            'slots':[str(s.material_slot_name) for s in mesh.static_materials],
            'sockets':sockets,'lods':mesh.get_num_lods(),
            'body_setup':mesh.get_editor_property('body_setup').get_path_name() if mesh.get_editor_property('body_setup') else None}

def weapons():
    require_editor_idle();results=[]
    finishes={'Gauntlet':(.38,.44),'Shotgun':(.35,.44),'GrenadeLauncher':(.45,.40),
              'RocketLauncher':(.32,.48),'LightningGun':(.40,.37),'PlasmaGun':(.30,.34),
              'BFG':(.42,.40)}
    assets=[('SM_W_'+name,name) for name in finishes]
    assets += [('Barrel/SM_W_GauntletBarrel','Gauntlet'),('Barrel/SM_W_BFGBarrel','BFG')]
    for asset,name in assets:
        package='/Game/Arena/OA/Weapons/'+asset;mesh=unreal.load_asset(package);assert mesh,package
        before=weapon_shape(mesh);backup(package);slots=list(mesh.static_materials);changed=[];preserved=[]
        for i,slot in enumerate(slots):
            source=slot.material_interface;assert source,(package,i)
            # Blend mode, not a filename guess, protects transparent lenses and effects.
            if source.get_editor_property('blend_mode')!=unreal.BlendMode.BLEND_OPAQUE:
                preserved.append(source.get_path_name());continue
            copy_name='Weapon_'+asset.rsplit('/',1)[-1].removeprefix('SM_W_')+'_'+str(i)
            target=DEST+'/Materials/M_'+copy_name;backup(target)
            material=finish_copy(source.get_path_name(),copy_name,*finishes[name])
            assert material.get_editor_property('blend_mode')==source.get_editor_property('blend_mode')
            assert material.get_editor_property('two_sided')==source.get_editor_property('two_sided')
            # The original color/emissive/opacity networks remain in the duplicate.
            for prop in (unreal.MaterialProperty.MP_BASE_COLOR,unreal.MaterialProperty.MP_EMISSIVE_COLOR,unreal.MaterialProperty.MP_OPACITY,unreal.MaterialProperty.MP_OPACITY_MASK):
                a=MEL.get_material_property_input_node(source,prop);b=MEL.get_material_property_input_node(material,prop)
                assert (a is None)==(b is None),(package,str(prop))
                if a:assert a.get_class()==b.get_class(),(package,str(prop))
            slot.material_interface=material;changed.append(material.get_path_name())
        mesh.set_editor_property('static_materials',slots)
        after=weapon_shape(mesh)
        assert all(before[k]==after[k] for k in before if k!='bounds'),(package,before,after)
        bound_error=max(abs(x-y) for x,y in zip(before['bounds'][0]+before['bounds'][1]+[before['bounds'][2]],after['bounds'][0]+after['bounds'][1]+[after['bounds'][2]]))
        # Material recompilation rounds cached double bounds back to render-data floats.
        assert bound_error<0.0001,(package,bound_error)
        assert EAL.save_loaded_asset(mesh);print('MODIFIED:',package)
        results.append({'mesh':package,'shape':before,'finishes':changed,'special_materials_preserved':preserved,'bounds_max_delta_cm':bound_error})
    save_report('weapons_assets',results);return results

def solid(name,color,metal=0,rough=.6,glow=0):
    package=DEST+'/Materials/M_CF_'+name;backup(package)
    mat=unreal.load_asset(package) if EAL.does_asset_exist(package) else unreal.AssetToolsHelpers.get_asset_tools().create_asset('M_CF_'+name,DEST+'/Materials',unreal.Material,unreal.MaterialFactoryNew())
    MEL.set_material_usage(mat,unreal.MaterialUsage.MATUSAGE_INSTANCED_STATIC_MESHES)
    MEL.set_material_usage(mat,unreal.MaterialUsage.MATUSAGE_NANITE)
    for prop,value,is_color in [(unreal.MaterialProperty.MP_BASE_COLOR,color,True),(unreal.MaterialProperty.MP_ROUGHNESS,rough,False),(unreal.MaterialProperty.MP_METALLIC,metal,False),(unreal.MaterialProperty.MP_EMISSIVE_COLOR,tuple(c*glow for c in color),True)]:
        node=MEL.get_material_property_input_node(mat,prop)
        if node is None:node=vector(mat,value) if is_color else constant(mat,value)
        if is_color:node.set_editor_property('constant',unreal.LinearColor(*value,1))
        else:node.set_editor_property('r',value)
        assert MEL.connect_material_property(node,'',prop)
    MEL.recompile_material(mat);assert EAL.save_loaded_asset(mat)
    print('MODIFIED:',package);return mat

def crossfire():
    require_editor_idle();package='/Game/Arena/Maps/DM_Crossfire';backup(package,'.umap');assert LES.load_level(package)
    before=gameplay_snapshot();collision=collision_snapshot()
    mats={k:unreal.load_asset(DEST+'/Materials/M_'+v) for k,v in {'Floor':'PanelFloor','Dark':'Graphite','Alloy':'CeramicAlloy'}.items()}
    assert all(mats.values())
    for k,c in [('Amber',(.72,.32,.055)),('Ice',(.13,.53,.64)),('Violet',(.42,.25,.58))]:
        mats[k]=solid(k,c,.18,.52);mats[k+'Light']=solid(k+'Light',c,0,.6,1.25)
    module=unreal.load_asset(DEST+'/Architecture/SM_BevelModule');assert module
    batches={};generated=set()
    def piece(kind,pos,size,material,yaw=0):
        key=kind+'_'+material+'_Bevel'
        batches.setdefault(key,{'material':material,'transforms':[]})['transforms'].append((pos,size,yaw))
    actors={a.get_actor_label():a for a in EAS.get_all_level_actors()}
    platforms=[('Deck_Main','Amber','00 / CROSSFIRE'),('Tower_West','Amber','01 / WEST'),('Tower_East','Amber','02 / EAST'),('Perch_Rail','Ice','03 / RAIL'),('Isle_Mega','Violet','04 / MEGA')]
    for label,accent,title in platforms:
        actor=actors[label];actor.static_mesh_component.set_material(0,mats['Floor'])
        center,extent=actor.get_actor_bounds(False);x,y,z=center.x,center.y,center.z+extent.z
        # Inset walking-surface markings: less than 1 cm above the original top.
        for side in (-1,1):
            piece('Deck',(x,y+side*(extent.y-20),z+.35),(extent.x*2-45,10,.6),accent+'Light')
            piece('Deck',(x+side*(extent.x-20),y,z+.35),(10,extent.y*2-65,.6),accent+'Light')
            # Thin facade panels hug the existing 100 cm collision slab.
            piece('Fascia',(x,y+side*(extent.y+.6),z-46),(extent.x*2-24,2,68),'Dark')
            piece('Fascia',(x+side*(extent.x+.6),y,z-46),(2,extent.y*2-24,68),'Dark')
            for t in range(-int(extent.x)+100,int(extent.x),240):
                piece('Clips',(x+t,y+side*(extent.y+1.7),z-40),(26,3,42),'Alloy')
            for t in range(-int(extent.y)+100,int(extent.y),240):
                piece('Clips',(x+side*(extent.x+1.7),y+t,z-40),(3,26,42),'Alloy')
        # Broad, low-contrast pad under each destination makes the pickup legible.
        if label!='Deck_Main':
            piece('Deck',(x,y,z+.36),(min(extent.x*1.4,430),min(extent.y*1.4,430),.65),accent)
        sign=spawn(unreal.TextRenderActor,'ModernCF_'+label+'_Sign',(x,y-extent.y+90,z+.9),unreal.Rotator(pitch=90,yaw=90,roll=0))
        text=sign.get_component_by_class(unreal.TextRenderComponent);text.set_text(title);text.set_world_size(40 if label=='Deck_Main' else 24)
        text.set_horizontal_alignment(unreal.HorizTextAligment.EHTA_CENTER);text.set_text_render_color(unreal.Color(r=170,g=198,b=205,a=255))
        text.set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION);text.set_cast_shadow(False)
        generated.add(sign.get_actor_label())
    # Keep the center combat lane open; route chevrons use painted surface strips.
    for dest,center,yaw,accent in [('West',(-770,200),180,'Amber'),('East',(770,200),0,'Amber'),('Rail',(0,780),90,'Ice'),('Mega',(-500,-780),-90,'Violet')]:
        angle=math.radians(yaw);forward=(math.cos(angle),math.sin(angle))
        for step in range(3):
            px=center[0]+forward[0]*step*100;py=center[1]+forward[1]*step*100
            for side in (-1,1):
                # Each arm ends at the route direction, with no floating geometry.
                a=angle+math.radians(side*135)
                piece('Route',(px+math.cos(a)*25,py+math.sin(a)*25,.45),(70,9,.7),accent,yaw+side*135)
    # Jump pads keep their meshes, placement, trigger volume and trajectory.
    for a in actors.values():
        if isinstance(a,unreal.ArenaJumpPad):
            label=a.get_actor_label();accent='Ice' if 'Perch' in label else 'Violet' if 'Bob' in label else 'Amber'
            a.get_editor_property('pad_mesh').set_material(0,mats[accent+'Light'])
        elif isinstance(a,unreal.ArenaMoverPlatform):
            a.get_editor_property('platform_mesh').set_material(0,mats['Violet'])
    # The reactor beneath the kill plane provides depth without adding playable surfaces.
    for i in range(16):
        a=2*math.pi*i/16;x,y=math.cos(a)*4200,math.sin(a)*4200
        piece('Background',(x,y,-2100),(1500,170,180),'Dark',math.degrees(a)+90)
        piece('Background',(x,y,-1995),(1040,16,12),'IceLight',math.degrees(a)+90)
    for x,y,h in [(-7600,4400,3900),(7400,5600,4800),(-7100,-6200,3000),(8000,-5900,3400)]:
        piece('Background',(x,y,-1600),(800,800,300),'Dark')
        piece('Background',(x,y,h/2-1500),(350,350,h),'Dark')
        piece('Background',(x,y,h-1450),(700,700,160),'Alloy')
        piece('Background',(x,y-179,h/2-1200),(36,8,h*.7),'IceLight')
    for key,data in batches.items():
        label='Visual_ModernCF_'+key;actor=actors.get(label)
        if actor is None:actor=EAS.spawn_actor_from_class(unreal.ArenaDecorationBatch,unreal.Vector());actor.set_actor_label(label)
        assert isinstance(actor,unreal.ArenaDecorationBatch),label
        comp=actor.get_editor_property('instances');comp.set_static_mesh(module)
        comp.set_material(0,mats[data['material']]);comp.set_collision_profile_name('NoCollision');comp.set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION)
        transforms=data['transforms']
        for i,(pos,size,yaw) in enumerate(transforms):
            t=unreal.Transform(location=unreal.Vector(*pos),rotation=unreal.Rotator(pitch=0,yaw=yaw,roll=0),scale=unreal.Vector(*(n/100 for n in size)))
            if i<comp.get_instance_count():assert comp.update_instance_transform(i,t,False,i==len(transforms)-1,True)
            else:comp.add_instance(t,False)
        while comp.get_instance_count()>len(transforms):assert comp.remove_instance(comp.get_instance_count()-1)
        assert comp.get_instance_count()==len(transforms)
        generated.add(label);print('MODIFIED:',label,len(transforms))
    # Preserve the former dressing in the map for recovery; superseded edges are hidden.
    for actor in EAS.get_all_level_actors():
        label=actor.get_actor_label()
        if label.startswith('Visual_') and ('_EdgeX' in label or '_EdgeY' in label or label.startswith('Visual_ModernCF_') and label not in generated):
            actor.set_actor_hidden_in_game(True);actor.set_is_temporarily_hidden_in_editor(True)
    assert before==gameplay_snapshot(),'Gameplay transforms changed'
    assert collision==collision_snapshot(),'Gameplay collision changed'
    assert LES.save_current_level()
    result={'gameplay':before,'collision':collision,'batches':{k:len(v['transforms']) for k,v in batches.items()},'signs':5,'generated':sorted(generated)}
    save_report('crossfire_assets',result);print('CROSSFIRE_VERIFIED',len(before),sum(result['batches'].values()))
    return result


def debris():
    require_editor_idle();rows=[];checked_materials=set()
    registry=unreal.AssetRegistryHelpers.get_asset_registry()
    assets=[d for d in registry.get_assets_by_path('/Game/Arena/OA/Gibs',True) if str(d.asset_class_path.asset_name)=='StaticMesh']
    assert len(assets)==11,'Expected the complete imported debris library'
    for data in assets:
        mesh=data.get_asset();package=mesh.get_path_name();backup(package)
        material_paths=[s.material_interface.get_path_name() for s in mesh.static_materials]
        for material_path in material_paths:
            if material_path in checked_materials:continue
            material=unreal.load_asset(material_path);backup(material_path)
            # UE can still request the Nanite variant during cooked resource setup.
            # Persist usage explicitly: editor auto-fixes cannot repair a cooked build.
            MEL.set_material_usage(material,unreal.MaterialUsage.MATUSAGE_NANITE)
            MEL.recompile_material(material);assert EAL.save_loaded_asset(material)
            assert MEL.has_material_usage(material,unreal.MaterialUsage.MATUSAGE_NANITE),material_path
            checked_materials.add(material_path)
        before=weapon_shape(mesh);body=mesh.get_editor_property('body_setup')
        collision=body.get_editor_property('agg_geom').export_text() if body else None
        settings=mesh.get_editor_property('nanite_settings');was_enabled=settings.enabled
        # These small, short-lived physics fragments use the ordinary static-mesh path.
        # That path also avoids cooked Nanite material permutations absent in the import.
        if was_enabled:
            settings.enabled=False;mesh.set_editor_property('nanite_settings',settings)
            assert EAL.save_loaded_asset(mesh)
        assert not mesh.get_editor_property('nanite_settings').enabled,package
        after=weapon_shape(mesh)
        assert all(before[k]==after[k] for k in before if k!='bounds'),package
        assert collision==(body.get_editor_property('agg_geom').export_text() if body else None),package
        rows.append({'mesh':package,'nanite_before':was_enabled,'nanite_after':False,'materials':[s.material_interface.get_path_name() for s in mesh.static_materials],'collision_preserved':True,'nanite_material_variants':True})
        print('MODIFIED:',package,'Nanite disabled')
    save_report('debris_assets',rows);return rows

if __name__=='__main__':
    weapons();crossfire();debris()
