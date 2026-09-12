"""Capture native Sarge poses in two-client L_TestRange PIE after ValidateArenaNetwork.start()."""
import unreal,json,os,traceback
import ValidateArenaNetwork as net
OUT=os.path.join(unreal.Paths.project_dir(),'Saved/Modernization')

def start():
    global state,handle,body,rig,model,cases
    cases=['Stand','AimUp','AimDown','Run','Back','Crouch','Air','Attack','Death1','Death2','Death3']
    model=unreal.load_asset('/Game/Arena/OA/Players/Sarge/PMD_Sarge')
    body=net.serverpawn.get_editor_property('md3_body_component')
    net.host.get_movement_component().set_movement_mode(unreal.MovementMode.MOVE_NONE)
    net.position(net.host,550,-470,100);net.hostpc.set_control_rotation(unreal.Rotator(pitch=-7,yaw=90,roll=0))
    net.position(net.serverpawn,550,0,90);net.position(net.client,550,0,90)
    state={'index':0,'phase':-1,'next':0,'rows':[],'done':False,'error':None}
    handle=unreal.register_slate_post_tick_callback(tick)

def tick(dt):
    try:
        now=unreal.GameplayStatics.get_time_seconds(net.w)
        if state['index']>=len(cases):
            for a in (net.serverpawn,net.client):
                a.get_movement_component().set_component_tick_enabled(True);a.get_movement_component().set_movement_mode(unreal.MovementMode.MOVE_WALKING)
            body.set_model(model);state['done']=True;save();unreal.unregister_slate_post_tick_callback(handle);return
        name=cases[state['index']]
        aim=unreal.Rotator(pitch=60 if name=='AimUp' else -60 if name=='AimDown' else 0,yaw=-90,roll=0)
        net.serverpc.set_control_rotation(aim);net.clientpc.set_control_rotation(aim)
        net.serverpawn.set_actor_rotation(unreal.Rotator(pitch=0,yaw=-90,roll=0),False)
        move=net.serverpawn.get_movement_component()
        if state['phase']==-1:
            body.set_model(model)
            for a in (net.serverpawn,net.client):
                a.get_movement_component().set_component_tick_enabled(True)
                a.get_movement_component().set_movement_mode(unreal.MovementMode.MOVE_WALKING)
                a.un_crouch(False)
            state['next']=now+.8;state['phase']=-2
        elif state['phase']==-2:
            if now>=state['next']:state['phase']=0
        elif state['phase']==0:
            body.set_model(model);body.set_first_person_hidden(True)
            move.set_component_tick_enabled(False);move.set_movement_mode(unreal.MovementMode.MOVE_NONE);move.set_editor_property('velocity',unreal.Vector())
            net.client.get_movement_component().set_movement_mode(unreal.MovementMode.MOVE_NONE)
            net.clientpc.set_control_rotation(unreal.Rotator(pitch=60 if name=='AimUp' else -60 if name=='AimDown' else 0,yaw=-90,roll=0))
            net.serverpc.set_control_rotation(unreal.Rotator(pitch=60 if name=='AimUp' else -60 if name=='AimDown' else 0,yaw=-90,roll=0))
            net.serverpawn.set_actor_rotation(unreal.Rotator(pitch=0,yaw=-90,roll=0),False)
            if name in ('Run','Back'):move.set_editor_property('velocity',unreal.Vector(0,-1000 if name=='Run' else 400,0))
            if name=='Air':move.set_movement_mode(unreal.MovementMode.MOVE_FALLING)
            if name=='Crouch':
                for a in (net.serverpawn,net.client):
                    a.get_movement_component().set_component_tick_enabled(True);a.get_movement_component().set_movement_mode(unreal.MovementMode.MOVE_WALKING)
            if name=='Attack':body.notify_attack(False)
            if name.startswith('Death'):body.notify_death(int(name[-1])-1,False)
            state['next']=now+(2.5 if name.startswith('Death') else .7);state['phase']=1
        elif state['phase']==1:
            if name=='Crouch':net.client.crouch(False)
            if now>=state['next']:
                comp=body.get_editor_property('rig_comp');weapon=net.serverpawn.get_editor_property('third_person_weapon_mesh')
                scale=weapon.get_world_scale();hand=comp.get_socket_location('hand_r')
                row={'pose':name,'bones':comp.get_num_bones(),'weapon_scale':[scale.x,scale.y,scale.z],'capsule_half_height':net.serverpawn.capsule_component.get_scaled_capsule_half_height(),'hand':[hand.x,hand.y,hand.z]}
                assert row['bones']==56,row
                assert all(abs(v-1)<.001 for v in row['weapon_scale']),row
                if name=='Crouch':assert row['capsule_half_height']<70,row
                row['aim_pitch']=net.serverpawn.get_base_aim_rotation().pitch
                expected=60 if name=='AimUp' else -60 if name=='AimDown' else 0
                assert abs(((row['aim_pitch']-expected+180)%360)-180)<1,row
                if name!='Crouch':assert abs(row['capsule_half_height']-88)<.1,row
                state['rows'].append(row)
                unreal.SystemLibrary.execute_console_command(net.w,'Shot SHOWUI filename='+os.path.join(OUT,'rig_'+name+'_'))
                state['next']=now+.4;state['phase']=2;save()
        elif state['phase']==2 and now>=state['next']:
            if name=='Crouch':
                net.client.un_crouch(False);net.serverpawn.un_crouch(False)
            state['index']+=1;state['phase']=-1
    except Exception:
        state['error']=traceback.format_exc();save();unreal.unregister_slate_post_tick_callback(handle)

def save():
    with open(os.path.join(OUT,'rig_runtime.json'),'w') as f:json.dump(state,f,indent=2)
