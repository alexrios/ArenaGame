"""Validate native roster poses, skins and grip alignment in two-client L_TestRange PIE."""
import unreal,json,os,traceback,math
import ValidateArenaNetwork as net
OUT=os.path.join(unreal.Paths.project_dir(),'Saved/ModernizationRoster')
REFERENCES={p['model']:p for p in json.load(open(os.path.join(unreal.Paths.project_dir(),'Saved/CharacterRepair/manifest.json')))['players']}

def quat_product(a,b):
    x,y,z,w=a;X,Y,Z,W=b
    return (w*X+x*W+y*Z-z*Y,w*Y-x*Z+y*W+z*X,w*Z+x*Y-y*X+z*W,w*W-x*X-y*Y-z*Z)


def start():
    global state,handle,body,rig,model,cases
    net.start();unreal.unregister_slate_post_tick_callback(net.handle)
    models=['sarge','angelyss','major','gargoyle','kyonshi','liz','neko','beret','assassin','smarine','sorceress']
    poses=['Stand','AimUp','AimDown','Run','Back','Crouch','Air','Attack','Death1','Death2','Death3']
    cases=[(m,p,-1) for m in models for p in poses]+[(m,'Stand',t) for m in models for t in (0,1)]
    model=unreal.load_asset('/Game/Arena/OA/Players/Sarge/PMD_Sarge')
    body=net.serverpawn.get_editor_property('md3_body_component')
    # Background PIE windows may be occluded: pose QA must still evaluate every bone.
    body.get_editor_property('rig_comp').set_editor_property('visibility_based_anim_tick_option',unreal.VisibilityBasedAnimTickOption.ALWAYS_TICK_POSE_AND_REFRESH_BONES)
    net.host.get_movement_component().set_movement_mode(unreal.MovementMode.MOVE_NONE)
    net.position(net.host,550,-470,100);net.hostpc.set_control_rotation(unreal.Rotator(pitch=-7,yaw=90,roll=0))
    net.position(net.serverpawn,550,0,90);net.position(net.client,550,0,90)
    state={'index':0,'phase':-1,'next':0,'rows':[],'done':False,'error':None}
    handle=unreal.register_slate_post_tick_callback(tick)

def tick(dt):
    global model
    try:
        now=unreal.GameplayStatics.get_time_seconds(net.w)
        if state['index']>=len(cases):
            for a in (net.serverpawn,net.client):
                a.get_movement_component().set_component_tick_enabled(True);a.get_movement_component().set_movement_mode(unreal.MovementMode.MOVE_WALKING)
            body.set_model(model);body.get_editor_property('rig_comp').set_editor_property('visibility_based_anim_tick_option',unreal.VisibilityBasedAnimTickOption.ONLY_TICK_POSE_WHEN_RENDERED);state['done']=True;save();unreal.unregister_slate_post_tick_callback(handle);return
        key,name,team=cases[state['index']]
        model=unreal.load_asset('/Game/Arena/OA/Players/'+key.capitalize()+'/PMD_'+key.capitalize())
        aim=unreal.Rotator(pitch=60 if name=='AimUp' else -60 if name=='AimDown' else 0,yaw=-90,roll=0)
        net.serverpc.set_control_rotation(aim);net.clientpc.set_control_rotation(aim)
        net.serverpawn.set_actor_rotation(unreal.Rotator(pitch=0,yaw=-90,roll=0),False)
        move=net.serverpawn.get_movement_component()
        if state['phase']==-1:
            body.set_model(model)
            for a in (net.serverpawn,net.client):
                net.position(a,550,0,100)
                a.get_movement_component().set_component_tick_enabled(True)
                a.get_movement_component().set_movement_mode(unreal.MovementMode.MOVE_WALKING)
                a.un_crouch(False)
            state['next']=now+.8;state['aim_ready']=None;state['deadline']=now+8;state['phase']=-2
        elif state['phase']==-2:
            if now>=state['next']:
                error=abs(((net.serverpawn.get_base_aim_rotation().pitch-aim.pitch+180)%360)-180)
                if error>=1:
                    assert now<state['deadline'],(key,name,'Aim replication timeout')
                    state['aim_ready']=None
                elif state['aim_ready'] is None:state['aim_ready']=now+.35
                elif now>=state['aim_ready']:state['phase']=0
        elif state['phase']==0:
            body.set_model(model);body.set_team_id(team);body.set_first_person_hidden(True)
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
            delay=.12 if name=='Attack' else .7
            if name.startswith('Death'):
                folder=os.path.join(unreal.Paths.project_dir(),'Saved/Modernization') if key=='sarge' else os.path.join(OUT,key.capitalize())
                info=json.load(open(os.path.join(folder,key+'_rig_report.json')))['anims']['BOTH_DEATH'+name[-1]]
                delay=abs(info['num'])/info['fps']+.3
            state['next']=now+delay;state['deadline']=now+max(6,delay);state['phase']=1
        elif state['phase']==1:
            if name=='Crouch':net.client.crouch(False)
            if now>=state['next']:
                expected=60 if name=='AimUp' else -60 if name=='AimDown' else 0
                observed=net.serverpawn.get_base_aim_rotation().pitch
                if abs(((observed-expected+180)%360)-180)>=1 and now<state['deadline']:return
                comp=body.get_editor_property('rig_comp');weapon=net.serverpawn.get_editor_property('third_person_weapon_mesh')
                scale=weapon.get_world_scale();hand=comp.get_socket_location('hand_r')
                position=net.serverpawn.get_actor_location()
                assert abs(position.x-550)<2 and abs(position.y)<2,(key,name,position)
                row={'position':[position.x,position.y,position.z],'model':key,'team':team,'pose':name,'bones':comp.get_num_bones(),'weapon_scale':[scale.x,scale.y,scale.z],'capsule_half_height':net.serverpawn.capsule_component.get_scaled_capsule_half_height(),'hand':[hand.x,hand.y,hand.z]}
                expected_bones=56 if key=='sarge' else json.load(open(os.path.join(OUT,key.capitalize(),key+'_rig_report.json')))['bones']
                assert row['bones']==expected_bones,row
                assert body.get_editor_property('lower_comp').get_skinned_asset() is None,row
                assert body.get_editor_property('upper_comp').get_skinned_asset() is None,row
                grip=weapon.get_world_location()-hand
                assert max(abs(grip.x),abs(grip.y),abs(grip.z))<.01,row
                variant=next(v for v in model.get_editor_property('skins') if str(v.get_editor_property('variant'))==('red' if team==0 else 'blue' if team==1 else 'default'))
                mats=sum((list(variant.get_editor_property(p+'_materials')) for p in ('lower','upper','head')),[])
                assert all(comp.get_material(i)==mat for i,mat in enumerate(mats)),row
                row['materials']=[m.get_path_name() for m in mats]
                assert all(abs(v-1)<.001 for v in row['weapon_scale']),row
                if name=='Crouch':assert row['capsule_half_height']<70,row
                row['aim_pitch']=net.serverpawn.get_base_aim_rotation().pitch
                bone=comp.get_socket_transform('spine_01',unreal.RelativeTransformSpace.RTS_COMPONENT).rotation.rotator()
                row['spine_pitch']=bone.pitch
                if name in ('AimUp','AimDown'):
                    actual=comp.get_socket_transform('spine_01',unreal.RelativeTransformSpace.RTS_COMPONENT).rotation
                    aim_quat=unreal.Rotator(pitch=expected,yaw=0,roll=0).quaternion()
                    ref=REFERENCES[key];idle=ref['anims']['LEGS_IDLE'];angles=[]
                    for f in range(idle['first'],idle['first']+abs(idle['num'])):
                        target=quat_product((aim_quat.x,aim_quat.y,aim_quat.z,aim_quat.w),ref['tag_tracks']['tag_torso'][f]['rotation'])
                        dot=abs(sum(a*b for a,b in zip((actual.x,actual.y,actual.z,actual.w),target)))
                        angles.append(math.degrees(2*math.acos(min(1,dot))))
                    row['spine_aim_error_degrees']=min(angles)
                    assert min(angles)<5,(key,name,'Evaluated spine',min(angles))
                expected=60 if name=='AimUp' else -60 if name=='AimDown' else 0
                assert abs(((row['aim_pitch']-expected+180)%360)-180)<1,row
                if name!='Crouch':assert abs(row['capsule_half_height']-88)<.1,row
                state['rows'].append(row)
                unreal.SystemLibrary.execute_console_command(net.w,'Shot SHOWUI filename='+os.path.join(OUT,key+'_'+name+'_'+str(team)+'_'))
                state['next']=now+.4;state['phase']=2;save()
        elif state['phase']==2 and now>=state['next']:
            if name=='Crouch':
                net.client.un_crouch(False);net.serverpawn.un_crouch(False)
            state['index']+=1;state['phase']=-1
    except Exception:
        state['error']=traceback.format_exc();save();unreal.unregister_slate_post_tick_callback(handle)

def save():
    with open(os.path.join(OUT,'roster_runtime.json'),'w') as f:json.dump(state,f,indent=2)
