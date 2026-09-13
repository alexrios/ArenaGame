"""Sample actual evaluated menu bones in standalone PIE after loading L_MainMenu.
start(False) records the broken baseline; start() requires animated native rigs.
Only the temporary play world is affected.
"""
import json, math, os, traceback
import unreal
OUT=os.path.join(unreal.Paths.project_dir(),'Saved/MenuTrainingPolish')

def start(expect_motion=True):
    global state, handle, world, figures
    worlds=unreal.EditorLevelLibrary.get_pie_worlds(False)
    assert len(worlds)==1, 'Use standalone PIE with one player'
    world=worlds[0]
    assert world.get_name().endswith('L_MainMenu')
    actors=unreal.GameplayStatics.get_all_actors_of_class(world,unreal.ArenaCharacter)
    figures=[]
    for actor in actors:
        if actor.get_actor_label().startswith('Visual_Menu_'):
            body=actor.get_editor_property('md3_body_component')
            rig=body.get_editor_property('rig_comp')
            assert rig.get_skeletal_mesh_asset() and rig.get_anim_instance()
            assert not body.get_editor_property('lower_comp').get_skeletal_mesh_asset()
            assert not body.get_editor_property('upper_comp').get_skeletal_mesh_asset()
            old=rig.get_editor_property('visibility_based_anim_tick_option')
            rig.set_editor_property('visibility_based_anim_tick_option',unreal.VisibilityBasedAnimTickOption.ALWAYS_TICK_POSE_AND_REFRESH_BONES)
            figures.append((actor,rig,old))
    assert len(figures)==2
    state={'expect_motion':expect_motion,'elapsed':0,'samples':0,'rows':{},'done':False,'error':None}
    for actor,rig,old in figures:
        state['rows'][actor.get_actor_label()]={'rig':rig.get_skeletal_mesh_asset().get_path_name(),'bones':rig.get_num_bones(),'max_translation_cm':0,'max_rotation_degrees':0,'initial':None}
    handle=unreal.register_slate_post_tick_callback(tick)

def tick(dt):
    try:
        state['elapsed']+=dt
        if state['elapsed']<.5:return
        state['samples']+=1
        for actor,rig,old in figures:
            row=state['rows'][actor.get_actor_label()]
            poses=[]
            for i in range(rig.get_num_bones()):
                t=rig.get_socket_transform(rig.get_bone_name(i),unreal.RelativeTransformSpace.RTS_COMPONENT)
                v,q=t.translation,t.rotation
                poses.append([v.x,v.y,v.z,q.x,q.y,q.z,q.w])
            if row['initial'] is None:row['initial']=poses
            else:
                for a,b in zip(row['initial'],poses):
                    distance=math.sqrt(sum((a[i]-b[i])**2 for i in range(3)))
                    dot=abs(sum(a[i]*b[i] for i in range(3,7)))
                    angle=math.degrees(2*math.acos(min(1,dot)))
                    row['max_translation_cm']=max(row['max_translation_cm'],distance)
                    row['max_rotation_degrees']=max(row['max_rotation_degrees'],angle)
        if state['elapsed']>=3:
            if state['expect_motion']:
                assert state['samples']>=8,state['samples']
                for name,row in state['rows'].items():
                    assert row['max_translation_cm']>.05 or row['max_rotation_degrees']>.5,(name,row)
            state['done']=True;state['passed']=True;finish()
    except Exception:
        state['error']=traceback.format_exc();finish()

def finish():
    unreal.unregister_slate_post_tick_callback(handle)
    for actor,rig,old in figures:rig.set_editor_property('visibility_based_anim_tick_option',old)
    report=dict(state)
    report['rows']={name:{k:v for k,v in row.items() if k!='initial'} for name,row in state['rows'].items()}
    os.makedirs(OUT,exist_ok=True)
    filename='menu_runtime.json' if state['expect_motion'] else 'before_runtime.json'
    with open(os.path.join(OUT,filename),'w') as f:json.dump(report,f,indent=2)
