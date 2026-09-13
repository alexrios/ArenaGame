"""Two-client Crossfire QA: persisted instances, collision, actual pads and teleporter.
Start a fresh listen-server PIE session with two clients, no bots and no warmup.
Only the test session is changed; close PIE afterward.
"""
import unreal,json,os,traceback,math
OUT=os.path.join(unreal.Paths.project_dir(),'Saved/ModernizationWorld')

def xyz(v):return [v.x,v.y,v.z]
def signature(a):
    c=a.get_editor_property('instances')
    return [[xyz(t.translation),[t.rotation.x,t.rotation.y,t.rotation.z,t.rotation.w],xyz(t.scale3d)] for t in [c.get_instance_transform(i,True) for i in range(c.get_instance_count())]]

def start():
    global state,handle,worlds,pc,pawn,pads,movers
    worlds=unreal.EditorLevelLibrary.get_pie_worlds(False);assert len(worlds)==2
    assert not unreal.GameplayStatics.get_all_actors_of_class(worlds[0],unreal.AIController)
    reference=json.load(open(os.path.join(OUT,'crossfire_assets.json')))
    state={'worlds':[],'pads':[],'phase':-1,'next':0,'done':False,'error':None,'mover_x':[[],[]]}
    signatures=[]
    for world in worlds:
        batches=unreal.GameplayStatics.get_all_actors_of_class(world,unreal.ArenaDecorationBatch)
        assert len(batches)==len(reference['batches'])
        sig={}
        for a in batches:
            c=a.get_editor_property('instances');key=a.get_actor_label().removeprefix('Visual_ModernCF_')
            assert c.get_instance_count()==reference['batches'][key],key
            assert c.get_collision_enabled()==unreal.CollisionEnabled.NO_COLLISION,key
            assert str(c.get_collision_profile_name())=='NoCollision',key
            assert not a.is_actor_tick_enabled() and not a.get_editor_property('replicates'),key
            sig[key]=signature(a)
        signatures.append(sig)
        ignore=list(unreal.GameplayStatics.get_all_actors_of_class(world,unreal.ArenaCharacter))+list(unreal.GameplayStatics.get_all_actors_of_class(world,unreal.ArenaPickupSpawner))
        hits=[]
        for label in ('Deck_Main','Tower_West','Tower_East','Perch_Rail','Isle_Mega'):
            values=reference['gameplay'][label];x,y,z=values[1];top=z+values[3][2]*50
            # Away from pickup centers, through visible markings to the original slab.
            hit=unreal.SystemLibrary.line_trace_single(world,unreal.Vector(x+60,y+60,top+200),unreal.Vector(x+60,y+60,top-150),unreal.TraceTypeQuery.ECC_VISIBILITY,False,ignore,unreal.DrawDebugTrace.NONE)
            assert hit,label
            data=hit.to_dict();assert data['blocking_hit'] and data['hit_actor'].get_actor_label()==label,(label,data)
            assert abs(data['impact_point'].z-top)<.01,(label,data)
            hits.append({'surface':label,'top_z':data['impact_point'].z})
        # Background ring is beyond the kill plane and must not become a false floor.
        hit=unreal.SystemLibrary.line_trace_single(world,unreal.Vector(4200,0,-1800),unreal.Vector(4200,0,-2400),unreal.TraceTypeQuery.ECC_VISIBILITY,False,ignore,unreal.DrawDebugTrace.NONE)
        assert hit is None or not hit.to_dict()['blocking_hit'],'Decoration blocked visibility'
        state['worlds'].append({'name':world.get_path_name(),'batches':len(batches),'instances':sum(len(v) for v in sig.values()),'surfaces':hits,'background_nonblocking':True})
    assert signatures[0]==signatures[1],'Client instance transforms differ'
    pc=unreal.GameplayStatics.get_player_controller(worlds[0],0);pawn=pc.get_controlled_pawn()
    pads=sorted(unreal.GameplayStatics.get_all_actors_of_class(worlds[0],unreal.ArenaJumpPad),key=lambda a:a.get_actor_label())
    movers=[unreal.GameplayStatics.get_all_actors_of_class(w,unreal.ArenaMoverPlatform)[0] for w in worlds]
    handle=unreal.register_slate_post_tick_callback(tick)

def save():
    with open(os.path.join(OUT,'crossfire_runtime.json'),'w') as f:json.dump(state,f,indent=2)

def tick(dt):
    try:
        assert pc.get_controlled_pawn()==pawn,'Test pawn died'
        now=unreal.GameplayStatics.get_time_seconds(worlds[0])
        for i,a in enumerate(movers):state['mover_x'][i].append(a.get_actor_location().x)
        if state['phase']>=0 and state['phase']<len(pads):
            row=state['pads'][-1];z=pawn.get_actor_location().z
            row['max_z']=max(row['max_z'],z);row['max_up_speed']=max(row['max_up_speed'],pawn.get_velocity().z)
        if now<state['next']:return
        if 0<=state['phase']<len(pads):
            row=state['pads'][-1]
            assert row['max_up_speed']>500 and abs(row['max_z']-row['target_z'])<25,row
        state['phase']+=1
        move=pawn.get_movement_component();move.stop_movement_immediately();move.set_movement_mode(unreal.MovementMode.MOVE_FALLING)
        if state['phase']<len(pads):
            pad=pads[state['phase']];p=pad.get_actor_location();p.z+=100
            pawn.set_actor_location(p,False,False)
            pc.set_control_rotation(unreal.Rotator(pitch=-10,yaw=90,roll=0))
            state['pads'].append({'pad':pad.get_actor_label(),'target_z':pad.get_editor_property('apex_target').get_actor_location().z,'max_z':p.z,'max_up_speed':0})
            state['next']=now+1.45
        elif state['phase']==len(pads):
            tp=unreal.GameplayStatics.get_all_actors_of_class(worlds[0],unreal.ArenaTeleporter)[0]
            state['teleport_expected']=xyz(tp.get_editor_property('destination').get_actor_location())
            pawn.set_actor_location(tp.get_actor_location(),False,False);state['next']=now+.6
            state['teleport_arrival']=xyz(pawn.get_actor_location())
            state['teleport_exit_velocity']=xyz(pawn.get_velocity())
        else:
            pos=pawn.get_actor_location();expected=state['teleport_expected']
            arrival=state['teleport_arrival']
            assert math.hypot(arrival[0]-expected[0],arrival[1]-expected[1])<25,(arrival,expected)
            assert math.hypot(*state['teleport_exit_velocity'][:2])>100,'Missing exit impulse'
            state['teleport_actual']=xyz(pos)
            state['mover_ranges']=[[min(v),max(v)] for v in state.pop('mover_x')]
            assert all(b-a>1000 for a,b in state['mover_ranges']),state['mover_ranges']
            pawn.set_actor_location(unreal.Vector(650,-1070,100),False,False);move.set_movement_mode(unreal.MovementMode.MOVE_NONE)
            pc.set_control_rotation(unreal.Rotator(pitch=-2,yaw=117,roll=0))
            state['done']=True;state['passed']=True;save();unreal.unregister_slate_post_tick_callback(handle)
    except Exception:
        state['error']=traceback.format_exc();save();unreal.unregister_slate_post_tick_callback(handle)
