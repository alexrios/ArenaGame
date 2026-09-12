"""Run start() in two-client listen-server PIE on L_TestRange, bots/warmup disabled.
Exercises real Enhanced Input and packed CMC/GAS RPCs at 30/80/150 ms RTT and 3% loss.
Writes evidence under Saved/Modernization; does not modify persistent assets.
"""
import unreal,json,os,traceback,math
OUT=os.path.join(unreal.Paths.project_dir(),'Saved/Modernization')

def start():
    global worlds,w,cw,hostpc,host,serverpc,serverpawn,clientpc,client,actions,subs,health,state,handle
    worlds=unreal.EditorLevelLibrary.get_pie_worlds(False);assert len(worlds)==2
    w,cw=worlds
    hostpc=unreal.GameplayStatics.get_player_controller(w,0);host=hostpc.get_controlled_pawn()
    serverpc=unreal.GameplayStatics.get_player_controller(w,1);serverpawn=serverpc.get_controlled_pawn()
    clientpc=unreal.GameplayStatics.get_player_controller(cw,0);client=clientpc.get_controlled_pawn()
    assert not unreal.GameplayStatics.get_game_state(w).get_editor_property('warmup')
    assert len(unreal.GameplayStatics.get_all_actors_of_class(w,unreal.ArenaCharacter))==2
    actions={x.get_name():x for x in unreal.ObjectIterator(unreal.InputAction) if x.get_outer()==client}
    subs=[s for s in unreal.ObjectIterator(unreal.EnhancedInputLocalPlayerSubsystem) if not s.get_name().startswith('Default__')]
    health=unreal.GameplayAttribute();health.import_text('(Attribute=/Script/ArenaCore.ArenaHealthSet:Health)')
    state={'index':0,'phase':0,'next':0,'rows':[],'done':False,'error':None}
    handle=unreal.register_slate_post_tick_callback(tick)
    print('NETWORK_QA_STARTED')

def command(text):
    for world in worlds:unreal.SystemLibrary.execute_console_command(world,text)

def input(name):
    if 'IA_Arena_'+name not in actions:
        actions.update({x.get_name():x for x in unreal.ObjectIterator(unreal.InputAction) if x.get_outer()==client})
    for sub in subs:sub.inject_input_vector_for_action(actions['IA_Arena_'+name],unreal.Vector(1,0,0),[],[])

def position(actor,x,y,z=100):
    actor.set_actor_location(unreal.Vector(x,y,z),False,True)
    actor.get_movement_component().stop_movement_immediately()

def write():
    with open(os.path.join(OUT,'network_runtime.json'),'w') as f:json.dump(state,f,indent=2)

def tick(dt):
    try:
        now=unreal.GameplayStatics.get_time_seconds(w)
        profiles=[(30,0),(80,0),(150,0),(150,3)]
        if state['index']>=len(profiles):
            command('Net PktLag=0');command('Net PktLoss=0');state['done']=True
            state['passed']=all(r['settled_error_cm']<8 and r['peak_z_cm']>180 and r['damage']==7 and r['miss_damage']==0 for r in state['rows'])
            write();unreal.unregister_slate_post_tick_callback(handle);return
        latency,loss=profiles[state['index']]
        phase=state['phase']
        if phase==0:
            # Spawn over-health decays by 1/s; wait for its baseline before measuring damage.
            if unreal.AbilitySystemLibrary.get_float_attribute(host,health)[0]>100:return
            command('Net PktLag='+str(latency//2));command('Net PktLoss='+str(loss))
            host.get_movement_component().set_movement_mode(unreal.MovementMode.MOVE_NONE);position(host,1000,800)
            state['row']={'configured_rtt_ms':latency,'packet_loss_percent':loss,'movement_samples':0,'peak_z_cm':100}
            state['next']=now+8;state['phase']=1
        elif phase==1 and now>=state['next']:
            for a in (serverpawn,client):
                position(a,0,-1400);a.get_movement_component().set_movement_mode(unreal.MovementMode.MOVE_WALKING)
            clientpc.set_control_rotation(unreal.Rotator())
            state['start']=now;state['jump']=False;state['impulse']=False;state['phase']=2
        elif phase==2:
            elapsed=now-state['start']
            if elapsed<2:input('MoveForward')
            if elapsed>.35 and not state['jump']:input('Jump');state['jump']=True
            if elapsed>.7 and not state['impulse']:
                serverpawn.get_movement_component().add_arena_impulse(unreal.Vector(-350,0,200),False,.2);state['impulse']=True
            state['row']['movement_samples']+=1
            state['row']['peak_z_cm']=max(state['row']['peak_z_cm'],client.get_actor_location().z)
            if elapsed>5:
                s=serverpawn.get_actor_location();c=client.get_actor_location()
                state['row']['settled_error_cm']=math.sqrt((s.x-c.x)**2+(s.y-c.y)**2+(s.z-c.z)**2)
                state['row']['distance_cm']=s.x
                state['row']['observed_ping_ms']=serverpc.player_state.get_ping_in_milliseconds()
                for a in (serverpawn,client):
                    a.get_movement_component().set_movement_mode(unreal.MovementMode.MOVE_NONE);position(a,500,0)
                position(host,1000,0);clientpc.set_control_rotation(unreal.Rotator(pitch=-7,yaw=0,roll=0))
                state['next']=now+1;state['phase']=3
        elif phase==3 and now>=state['next']:
            state['hp']=unreal.AbilitySystemLibrary.get_float_attribute(host,health)[0]
            input('Fire');state['next']=now+2;state['phase']=4
        elif phase==4 and now>=state['next']:
            state['row']['damage']=state['hp']-unreal.AbilitySystemLibrary.get_float_attribute(host,health)[0]
            clientpc.set_control_rotation(unreal.Rotator(pitch=0,yaw=90,roll=0));state['next']=now+1;state['phase']=5
        elif phase==5 and now>=state['next']:
            state['hp']=unreal.AbilitySystemLibrary.get_float_attribute(host,health)[0];input('Fire');state['next']=now+2;state['phase']=6
        elif phase==6 and now>=state['next']:
            state['row']['miss_damage']=state['hp']-unreal.AbilitySystemLibrary.get_float_attribute(host,health)[0]
            state['rows'].append(state['row']);state['index']+=1;state['phase']=0;write()
    except Exception:
        state['error']=traceback.format_exc();write();command('Net PktLag=0');command('Net PktLoss=0')
        unreal.unregister_slate_post_tick_callback(handle)


def start_motion():
    global motion,motion_handle,remote_host
    remote_host=next(a for a in unreal.GameplayStatics.get_all_actors_of_class(cw,unreal.ArenaCharacter) if a!=client)
    motion={'index':0,'phase':0,'rows':[],'done':False,'error':None}
    motion_handle=unreal.register_slate_post_tick_callback(motion_tick)
    print('MOVING_REWIND_QA_STARTED')

def motion_write():
    with open(os.path.join(OUT,'rewind_moving.json'),'w') as f:json.dump(motion,f,indent=2)

def motion_tick(dt):
    try:
        now=unreal.GameplayStatics.get_time_seconds(w)
        cases=[(30,0),(30,1),(80,0),(80,1),(150,0),(150,1)]
        if motion['index']>=len(cases):
            command('Net PktLag=0');command('Arena.Net.Rewind 1');motion['done']=True
            motion['passed']=all(r['damage']==(7 if r['rewind'] else 0) for r in motion['rows'])
            motion_write();unreal.unregister_slate_post_tick_callback(motion_handle);return
        latency,enabled=cases[motion['index']]
        if motion['phase']==0:
            command('Net PktLag='+str(latency//2));command('Arena.Net.Rewind '+str(enabled))
            for a in (host,serverpawn,client):a.get_movement_component().set_movement_mode(unreal.MovementMode.MOVE_NONE)
            position(host,1000,-1200);position(serverpawn,500,0);position(client,500,0)
            motion['next']=now+6;motion['phase']=1
        elif motion['phase']==1 and now>=motion['next']:
            motion['start']=now;motion['fired']=False;motion['phase']=2
            motion['row']={'configured_rtt_ms':latency,'rewind':bool(enabled)}
        elif motion['phase']==2:
            elapsed=now-motion['start']
            if elapsed<2.4:
                position(host,1000,-1200+elapsed*1000)
                visual=remote_host.get_editor_property('md3_body_component').get_world_location()
                eye=client.get_editor_property('first_person_camera').get_world_location()
                delta=visual-eye
                rotation=unreal.Rotator(pitch=math.degrees(math.atan2(delta.z,math.hypot(delta.x,delta.y))),yaw=math.degrees(math.atan2(delta.y,delta.x)),roll=0)
                clientpc.set_control_rotation(rotation)
                if elapsed>=1.2 and not motion['fired']:
                    motion['fired']=True;motion['hp']=unreal.AbilitySystemLibrary.get_float_attribute(host,health)[0]
                    motion['row']['visible_age_ms']=(host.get_actor_location().y-visual.y)
                    motion['row']['observed_ping_ms']=serverpc.player_state.get_ping_in_milliseconds()
                    input('Fire')
            if elapsed>=3:
                motion['row']['damage']=motion['hp']-unreal.AbilitySystemLibrary.get_float_attribute(host,health)[0]
                motion['rows'].append(motion['row']);motion['index']+=1;motion['phase']=0;motion_write()
    except Exception:
        motion['error']=traceback.format_exc();motion_write();command('Net PktLag=0');command('Arena.Net.Rewind 1')
        unreal.unregister_slate_post_tick_callback(motion_handle)
