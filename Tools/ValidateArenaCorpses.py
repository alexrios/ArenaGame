"""Run in two-client L_TestRange PIE, bots disabled; checks native-rig corpse landing and replication."""
import unreal,json,traceback
ws=unreal.EditorLevelLibrary.get_pie_worlds(False);w=ws[0]
p0=unreal.GameplayStatics.get_player_controller(w,0);a=p0.get_controlled_pawn()
p1=unreal.GameplayStatics.get_player_controller(w,1);c1=unreal.GameplayStatics.get_player_controller(ws[1],0)
a.get_movement_component().set_movement_mode(unreal.MovementMode.MOVE_NONE)
a.set_actor_location(unreal.Vector(950,-460,100),False,False)
p0.set_control_rotation(unreal.Rotator(pitch=-12,yaw=83.8,roll=0))
cf_cases=[('air',(1000,0,420),88),('ground',(1000,0,90),88),('pickup',(-800,-250,420),88),('ramp',(2350,1700,420),169.12)]
cf={'stage':0,'next':0,'rows':[],'error':None,'passed':False}
cf_refs={}
def cf_save():
    json.dump(cf,open(unreal.Paths.project_dir()+'Saved/Modernization/corpses_runtime.json','w'),indent=2)
def cf_tick(dt):
    try:
        now=unreal.GameplayStatics.get_time_seconds(w)
        if now<cf['next']:return
        name,pos,z=cf_cases[cf['stage']//3];phase=cf['stage']%3
        if phase==0:
            pawn=p1.get_controlled_pawn()
            p1.call_method('ServerSetCharacterModel',('sarge',))
            pawn.get_movement_component().set_movement_mode(unreal.MovementMode.MOVE_NONE)
            pawn.set_actor_location(unreal.Vector(*pos),False,False)
            a.set_actor_location(unreal.Vector(pos[0]-50,pos[1]-460,100 if name!='ramp' else 260),False,False)
            cf_refs['server']=pawn;cf_refs['client']=c1.get_controlled_pawn()
            cf['next']=now+0.8
        elif phase==1:
            pawn=cf_refs['server']
            pawn.get_movement_component().set_movement_mode(unreal.MovementMode.MOVE_FALLING)
            source=unreal.AbilitySystemLibrary.get_ability_system_component(a)
            tag=unreal.GameplayTag();tag.import_text('(TagName="Arena.Data.Damage")')
            spec=source.make_outgoing_spec(unreal.load_class(None,'/Script/ArenaCore.ArenaGE_Damage'),1,source.make_effect_context())
            spec=unreal.AbilitySystemLibrary.assign_tag_set_by_caller_magnitude(spec,tag,125)
            source.apply_gameplay_effect_spec_to_target(spec,unreal.AbilitySystemLibrary.get_ability_system_component(pawn))
            assert pawn.is_dead(),name
            pawn.set_life_span(30)
            cf['next']=now+3
        else:
            pawn=cf_refs['server'];remote=cf_refs['client']
            loc=pawn.get_actor_location();net=remote.get_actor_location()
            row={'case':name,'server':[loc.x,loc.y,loc.z],'client':[net.x,net.y,net.z],'settled':not pawn.is_actor_tick_enabled(),'pitch':pawn.get_actor_rotation().pitch}
            cf['rows'].append(row)
            assert pawn.is_dead() and row['settled'],row
            assert abs(loc.z-z)<2 and abs(loc.z-net.z)<2,row
            if name=='air':
                old_mesh=pawn.get_editor_property('md3_body_component').get_editor_property('rig_comp').get_skinned_asset()
                p1.call_method('ServerSetCharacterModel',('neko',))
                assert old_mesh==pawn.get_editor_property('md3_body_component').get_editor_property('rig_comp').get_skinned_asset()
                assert pawn.is_dead()
                row['model_change_preserved_corpse']=True
            unreal.SystemLibrary.execute_console_command(w,'Shot SHOWUI filename='+unreal.Paths.project_dir()+'Saved/Modernization/corpse_'+name+'_')
            cf['next']=now+4
        cf['stage']+=1
        if cf['stage']==12:
            cf['passed']=True;cf_save();unreal.unregister_slate_post_tick_callback(cf_handle)
    except Exception:
        cf['error']=traceback.format_exc();cf_save();unreal.unregister_slate_post_tick_callback(cf_handle)
cf_handle=unreal.register_slate_post_tick_callback(cf_tick)
print('FINAL_CORPSE_REGRESSION_STARTED')
