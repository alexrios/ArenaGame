"""Fresh standalone PIE on L_TrainingCenter. Exercises actual Enhanced Input firing.
Keep the floating game window active so Enhanced Input receives injected actions.
Writes Saved/TrainingCenter/runtime.json; changes only the temporary play session.
"""
import unreal, json, os, traceback
OUT=os.path.join(unreal.Paths.project_dir(),'Saved/TrainingCenter')

def start():
    global state,handle,world,pc,pawn,targets,target,fire,inputs,mode,weapons
    worlds=unreal.EditorLevelLibrary.get_pie_worlds(False);assert len(worlds)==1,'Use standalone PIE with one player'
    world=worlds[0];mode=unreal.GameplayStatics.get_game_mode(world)
    assert isinstance(mode,unreal.ArenaTrainingGameMode)
    assert not unreal.GameplayStatics.get_all_actors_of_class(world,unreal.AIController),'Unexpected fighting bots'
    gs=unreal.GameplayStatics.get_game_state(world)
    assert gs.get_editor_property('frag_limit')==0 and gs.get_editor_property('time_limit_seconds')==0 and not gs.get_editor_property('warmup')
    pc=unreal.GameplayStatics.get_player_controller(world,0);pawn=pc.get_controlled_pawn();pc.set_ignore_look_input(True)
    # Activating the OS window alone can leave Slate focus on an editor widget.
    # Restore viewport focus before testing the real Enhanced Input action.
    unreal.WidgetLibrary.set_input_mode_game_only(pc)
    unreal.WidgetLibrary.set_focus_to_game_viewport()
    targets=sorted(unreal.GameplayStatics.get_all_actors_of_class(world,unreal.ArenaTrainingTarget),key=lambda a:a.get_actor_label())
    assert len(targets)==5
    for a in targets:
        rigs=[m for m in a.get_components_by_class(unreal.SkeletalMeshComponent) if m.get_skeletal_mesh_asset()]
        assert len(rigs)==1 and rigs[0].get_name()=='ArenaRig',a.get_actor_label()
        assert a.get_target_health()==100 and not a.is_dead()
    target=targets[1]
    fire=next(a for a in unreal.ObjectIterator(unreal.InputAction) if a.get_name()=='IA_Arena_Fire' and a.get_outer()==pawn)
    inputs=[s for s in unreal.ObjectIterator(unreal.EnhancedInputLocalPlayerSubsystem) if not s.get_name().startswith('Default__')]
    weapons=['Machinegun','Shotgun','GrenadeLauncher','RocketLauncher','LightningGun','Railgun','PlasmaGun','Gauntlet']
    state={'results':[],'case':-1,'case_start':0,'fired':0,'done':False,'error':None,'target_ranges':{a.get_actor_label():[a.get_actor_location().y,a.get_actor_location().y] for a in targets},'initial_damage':mode.get_editor_property('total_damage'),'initial_destroyed':mode.get_editor_property('targets_destroyed')}
    handle=unreal.register_slate_post_tick_callback(tick)

def save():
    with open(os.path.join(OUT,'runtime.json'),'w') as f:json.dump(state,f,indent=2)

def ammo(name):
    if name=='Gauntlet':return None
    attr=unreal.get_default_object(getattr(unreal,'ArenaWD_'+name)).get_editor_property('ammo_attribute')
    value,valid=unreal.AbilitySystemLibrary.get_float_attribute(pawn,attr);assert valid,name
    return value

def tick(dt):
    try:
        now=unreal.GameplayStatics.get_time_seconds(world)
        assert pc.get_controlled_pawn()==pawn,'Shooter died'
        for a in targets:
            values=state['target_ranges'][a.get_actor_label()];y=a.get_actor_location().y
            values[0]=min(values[0],y);values[1]=max(values[1],y)
        if state['case']>=0:
            row=state['results'][-1]
            row['min_health']=min(row['min_health'],target.get_target_health())
            row['damage']=target.get_editor_property('damage_received')-row['damage_before']
            row['reset_count']=target.get_editor_property('reset_count')
            row['projectiles_peak']=max(row['projectiles_peak'],len(unreal.GameplayStatics.get_all_actors_of_class(world,unreal.ArenaProjectile)))
        if state['case']<0 or now-state['case_start']>4.8:
            if state['case']>=0:
                row=state['results'][-1];row['ammo_after']=ammo(row['weapon'])
                assert row['damage']>0 and row['min_health']<100,row
                assert row['ammo_after'] is None or row['ammo_after']==200,row
                if row['min_health']==0:assert row['reset_count']>row['reset_before'] and target.get_target_health()==100,row
            state['case']+=1
            if state['case']==len(weapons):
                for a in targets:
                    lo,hi=state['target_ranges'][a.get_actor_label()]
                    assert hi-lo>(300 if a.get_actor_label().endswith('4') else 500) if not a.get_editor_property('track_offset').is_nearly_zero() else hi-lo<.01
                state['total_damage']=mode.get_editor_property('total_damage');state['targets_destroyed']=mode.get_editor_property('targets_destroyed')
                assert state['total_damage']>state['initial_damage'] and state['targets_destroyed']>state['initial_destroyed']
                state['done']=True;state['passed']=True;save();unreal.unregister_slate_post_tick_callback(handle);return
            name=weapons[state['case']]
            if state['case']>0:pawn.get_weapon_component().select_next_weapon()
            actual=pawn.get_editor_property('first_person_weapon_mesh').static_mesh.get_name();assert actual=='SM_W_'+name,(name,actual)
            target.reset_target()
            loc=target.get_actor_location();loc.x-=110 if name=='Gauntlet' else 500
            pawn.set_actor_location(loc,False,False);pawn.get_movement_component().stop_movement_immediately()
            aim=unreal.MathLibrary.find_look_at_rotation(pc.get_player_view_point()[0],target.get_actor_location())
            pc.set_control_rotation(aim)
            state['case_start']=now;state['fired']=0
            state['results'].append({'weapon':name,'equipped':actual,'damage_before':target.get_editor_property('damage_received'),'damage':0,'min_health':100,'reset_before':target.get_editor_property('reset_count'),'projectiles_peak':0})
        row=state['results'][-1];elapsed=now-state['case_start']
        shots=3 if row['weapon']=='Gauntlet' else 5 if row['weapon']=='LightningGun' else 1
        interval=.45 if row['weapon']=='Gauntlet' else .12
        if elapsed>1+state['fired']*interval and state['fired']<shots:
            pc.set_control_rotation(unreal.MathLibrary.find_look_at_rotation(pc.get_player_view_point()[0],target.get_actor_location()))
            for sub in inputs:sub.inject_input_vector_for_action(fire,unreal.Vector(1,0,0),[],[])
            state['fired']+=1
    except Exception:
        state['error']=traceback.format_exc();save();unreal.unregister_slate_post_tick_callback(handle)


def start_extras():
    global extra,extra_handle,extra_world,extra_pc,extra_pawn,extra_target,extra_cover,extra_cover_transform,extra_fire,extra_inputs,health_attr
    extra_world=unreal.EditorLevelLibrary.get_pie_worlds(False)[0]
    extra_pc=unreal.GameplayStatics.get_player_controller(extra_world,0);extra_pawn=extra_pc.get_controlled_pawn()
    extra_pc.set_ignore_look_input(True)
    extra_target=next(a for a in unreal.GameplayStatics.get_all_actors_of_class(extra_world,unreal.ArenaTrainingTarget) if a.get_actor_label()=='TC_Target_1')
    extra_cover=next(a for a in unreal.GameplayStatics.get_all_actors_of_class(extra_world,unreal.StaticMeshActor) if a.get_actor_label()=='TC_SplashCover')
    extra_cover_transform=extra_cover.get_actor_transform()
    extra_cover.static_mesh_component.set_mobility(unreal.ComponentMobility.MOVABLE)
    extra_fire=next(a for a in unreal.ObjectIterator(unreal.InputAction) if a.get_name()=='IA_Arena_Fire' and a.get_outer()==extra_pawn)
    extra_inputs=[s for s in unreal.ObjectIterator(unreal.EnhancedInputLocalPlayerSubsystem) if not s.get_name().startswith('Default__')]
    for i in range(8):
        if extra_pawn.get_editor_property('first_person_weapon_mesh').static_mesh.get_name()=='SM_W_RocketLauncher':break
        extra_pawn.get_weapon_component().select_next_weapon()
    health_attr=unreal.GameplayAttribute()
    text=unreal.get_default_object(unreal.ArenaWD_Machinegun).get_editor_property('ammo_attribute').export_text()
    health_attr.import_text(text.replace('Bullets','Health').replace('ArenaAmmoSet','ArenaHealthSet'))
    extra={'phase':-1,'next':0,'done':False,'error':None,'min_health':100,'max_up_speed':0,'saw_death':False}
    extra_handle=unreal.register_slate_post_tick_callback(extra_tick)

def extra_tick(dt):
    try:
        now=unreal.GameplayStatics.get_time_seconds(extra_world)
        if extra['phase']==1:
            for pr in unreal.GameplayStatics.get_all_actors_of_class(extra_world,unreal.ArenaProjectile):
                v=pr.get_actor_location();extra.setdefault('projectile_samples',[]).append([v.x,v.y,v.z])
            for fx in unreal.GameplayStatics.get_all_actors_of_class(extra_world,unreal.ArenaCombatEffect):
                v=fx.get_actor_location();point=[v.x,v.y,v.z]
                if point not in extra.setdefault('effect_samples',[]):extra['effect_samples'].append(point)
        if extra['phase'] in (5,6):
            hp,valid=unreal.AbilitySystemLibrary.get_float_attribute(extra_pawn,health_attr);assert valid
            extra['min_health']=min(extra['min_health'],hp)
            extra['max_up_speed']=max(extra['max_up_speed'],extra_pawn.get_velocity().z)
        if extra['phase']==7:extra['saw_death']=extra['saw_death'] or extra_pc.get_controlled_pawn()!=extra_pawn or extra_pawn.is_dead()
        if now<extra['next']:return
        extra['phase']+=1;p=extra['phase'];loc=extra_target.get_actor_location()
        if p in (0,2):
            if p==2:
                extra['visible_splash']=extra_target.get_editor_property('damage_received')-extra['damage_before'];assert 0<extra['visible_splash']<100,extra
            extra_target.reset_target();extra['damage_before']=extra_target.get_editor_property('damage_received')
            cover=unreal.Vector(loc.x+160,loc.y+130,88) if p==0 else unreal.Vector(loc.x-150,loc.y,88)
            extra_cover.set_actor_location(cover,False,False)
            assert (extra_cover.get_actor_location()-cover).length()<.01,'QA cover did not move'
            extra_pawn.set_actor_location(unreal.Vector(loc.x-600,loc.y,90),False,False)
            extra_pawn.get_movement_component().stop_movement_immediately()
            extra_pc.set_control_rotation(unreal.MathLibrary.find_look_at_rotation(extra_pawn.get_actor_location()+unreal.Vector(0,0,68),extra_cover.get_actor_location()))
            extra['next']=now+1
        elif p in (1,3,5):
            for sub in extra_inputs:sub.inject_input_vector_for_action(extra_fire,unreal.Vector(1,0,0),[],[])
            extra['next']=now+1.2
        elif p==4:
            extra['blocked_splash']=extra_target.get_editor_property('damage_received')-extra['damage_before'];assert extra['blocked_splash']==0,extra
            extra_cover.set_actor_transform(extra_cover_transform,False,False)
            extra_pawn.set_actor_location(unreal.Vector(-250,0,90),False,False)
            extra_pawn.get_movement_component().stop_movement_immediately()
            extra_pc.set_control_rotation(unreal.Rotator(pitch=-89,yaw=0,roll=0))
            extra['next']=now+.61
        elif p==6:
            assert extra['max_up_speed']>100,extra
            extra['next']=now+2
        elif p==7:
            hp,valid=unreal.AbilitySystemLibrary.get_float_attribute(extra_pawn,health_attr);assert valid and hp>=100
            extra['recovered_health']=hp
            extra_pawn.set_actor_location(unreal.Vector(-1050,0,-400),False,False)
            extra['next']=now+3
        elif p==8:
            new_pawn=extra_pc.get_controlled_pawn();assert extra['saw_death'] and new_pawn and new_pawn!=extra_pawn
            extra['respawn_position']=[new_pawn.get_actor_location().x,new_pawn.get_actor_location().y,new_pawn.get_actor_location().z]
            names=[]
            for i in range(8):
                names.append(new_pawn.get_editor_property('first_person_weapon_mesh').static_mesh.get_name())
                new_pawn.get_weapon_component().select_next_weapon()
            assert len(set(names))==8,names
            extra['respawn_weapons']=names;extra['done']=True;extra['passed']=True
            extra_cover.static_mesh_component.set_mobility(unreal.ComponentMobility.STATIC)
            with open(os.path.join(OUT,'extras.json'),'w') as f:json.dump(extra,f,indent=2)
            unreal.unregister_slate_post_tick_callback(extra_handle)
    except Exception:
        unreal.GameplayStatics.set_global_time_dilation(extra_world,1)
        extra['error']=traceback.format_exc()
        with open(os.path.join(OUT,'extras.json'),'w') as f:json.dump(extra,f,indent=2)
        extra_cover.set_actor_transform(extra_cover_transform,False,False)
        extra_cover.static_mesh_component.set_mobility(unreal.ComponentMobility.STATIC)
        unreal.unregister_slate_post_tick_callback(extra_handle)


def start_health_probe():
    """Slow only the health observation, after the normal weapon switch lockout."""
    global health_probe,health_handle,hp_world,hp_pc,hp_pawn,hp_fire,hp_inputs,hp_attr
    hp_world=unreal.EditorLevelLibrary.get_pie_worlds(False)[0]
    hp_pc=unreal.GameplayStatics.get_player_controller(hp_world,0);hp_pawn=hp_pc.get_controlled_pawn()
    hp_pc.set_ignore_look_input(True)
    for i in range(8):
        if hp_pawn.get_editor_property('first_person_weapon_mesh').static_mesh.get_name()=='SM_W_RocketLauncher':break
        hp_pawn.get_weapon_component().select_next_weapon()
    hp_pawn.set_actor_location(unreal.Vector(-250,0,90),False,False);hp_pawn.get_movement_component().stop_movement_immediately()
    hp_pc.set_control_rotation(unreal.Rotator(pitch=-89,yaw=0,roll=0))
    hp_fire=next(a for a in unreal.ObjectIterator(unreal.InputAction) if a.get_name()=='IA_Arena_Fire' and a.get_outer()==hp_pawn)
    hp_inputs=[s for s in unreal.ObjectIterator(unreal.EnhancedInputLocalPlayerSubsystem) if not s.get_name().startswith('Default__')]
    hp_attr=unreal.GameplayAttribute()
    text=unreal.get_default_object(unreal.ArenaWD_Machinegun).get_editor_property('ammo_attribute').export_text()
    hp_attr.import_text(text.replace('Bullets','Health').replace('ArenaAmmoSet','ArenaHealthSet'))
    health_probe={'elapsed':0,'min_health':200,'samples':[],'slowed':False,'fired':False,'done':False,'error':None}
    health_handle=unreal.register_slate_post_tick_callback(health_tick)

def health_tick(dt):
    try:
        health_probe['elapsed']+=dt;t=health_probe['elapsed']
        hp,valid=unreal.AbilitySystemLibrary.get_float_attribute(hp_pawn,hp_attr);assert valid
        health_probe['min_health']=min(health_probe['min_health'],hp)
        if not health_probe['samples'] or health_probe['samples'][-1][1]!=hp:health_probe['samples'].append([t,hp])
        if t>1 and not health_probe['slowed']:
            unreal.GameplayStatics.set_global_time_dilation(hp_world,.1);health_probe['slowed']=True
        if t>1.5 and not health_probe['fired']:
            for sub in hp_inputs:sub.inject_input_vector_for_action(hp_fire,unreal.Vector(1,0,0),[],[])
            health_probe['fired']=True
        if t>6:
            unreal.GameplayStatics.set_global_time_dilation(hp_world,1)
            assert health_probe['min_health']<100 and hp>=100,health_probe
            health_probe['done']=True;health_probe['passed']=True
            with open(os.path.join(OUT,'health_probe.json'),'w') as f:json.dump(health_probe,f,indent=2)
            unreal.unregister_slate_post_tick_callback(health_handle)
    except Exception:
        unreal.GameplayStatics.set_global_time_dilation(hp_world,1)
        health_probe['error']=traceback.format_exc()
        with open(os.path.join(OUT,'health_probe.json'),'w') as f:json.dump(health_probe,f,indent=2)
        unreal.unregister_slate_post_tick_callback(health_handle)
