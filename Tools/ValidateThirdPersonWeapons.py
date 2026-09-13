"""Run in two-world PIE on L_TestRange with no bots/warmup and a fresh loadout.
Checks all 11 OA bodies with all 8 weapons on the server and remote client.
This changes only the test session; start a fresh PIE session afterward.
"""
import unreal, json, os, traceback

wp_worlds = unreal.EditorLevelLibrary.get_pie_worlds(False)
assert len(wp_worlds) == 2, 'Use listen-server PIE with two players'
wp_server, wp_client = wp_worlds
wp_pc = unreal.GameplayStatics.get_player_controller(wp_server, 1)
wp_target = wp_pc.get_controlled_pawn()
wp_remote = unreal.GameplayStatics.get_player_controller(wp_client, 0).get_controlled_pawn()
assert not wp_target.is_locally_controlled() and wp_remote.is_locally_controlled(), 'Expected the remote player and its owning client'
wp_component = wp_target.get_editor_property('weapon_component')
wp_pickups = sorted([a for a in unreal.GameplayStatics.get_all_actors_of_class(wp_server, unreal.ArenaPickupSpawner)
                     if a.get_actor_label().startswith('Rack_W_')], key=lambda a:a.get_actor_label())
assert len(wp_pickups) == 6, 'Use the complete weapon rack'
wp_models = ['angelyss','sarge','neko','major','gargoyle','kyonshi','liz','beret','assassin','smarine','sorceress','angelyss']
wp_weapons = ['Gauntlet','Machinegun','Shotgun','GrenadeLauncher','RocketLauncher','LightningGun','Railgun','PlasmaGun']
wp_state = {'pickup':0, 'case':-1, 'next':0, 'results':[], 'done':False, 'error':None}
wp_target.get_movement_component().set_movement_mode(unreal.MovementMode.MOVE_NONE)
wp_manifest = json.load(open(os.path.join(unreal.Paths.project_dir(),'Saved/CharacterRepair/manifest.json')))
wp_entries = {p['model']:p for p in wp_manifest['players']}

def wp_close():
    unreal.unregister_slate_post_tick_callback(wp_handle)
    path = os.path.join(unreal.Paths.project_dir(),'Saved/ThirdPersonWeapons/runtime.json')
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path,'w') as f: json.dump(wp_state,f,indent=2)

def wp_unit(v, expected=1):
    return max(abs(n-expected) for n in (v.x,v.y,v.z)) < 0.001

def wp_sample(model, weapon):
    row = {'model':model, 'weapon':weapon, 'worlds':[]}
    for pawn in (wp_target, wp_remote):
        body = pawn.get_editor_property('md3_body_component')
        lower = body.get_editor_property('lower_comp')
        rig = body.get_editor_property('rig_comp')
        native = rig.get_skinned_asset() is not None
        if native:
            assert rig.get_skinned_asset().get_name() == 'SK_'+model.capitalize()+'_Rig',model
            assert lower.get_skinned_asset() is None,model
        else:
            assert lower.get_skinned_asset().get_name() == 'SK_'+model.capitalize()+'_Lower',model
        mount = body.get_weapon_attach()
        mesh = pawn.get_editor_property('third_person_weapon_mesh')
        assert mesh.static_mesh.get_name() == 'SM_W_'+weapon, (model, weapon, mesh.static_mesh)
        assert wp_unit(mount.get_editor_property('relative_scale3d')), (model, 'tag scale', mount.get_editor_property('relative_scale3d'))
        assert wp_unit(mesh.get_editor_property('relative_scale3d')), (model, 'relative scale')
        assert wp_unit(mesh.get_world_scale()), (model, 'world scale', mesh.get_world_scale())
        offset = mesh.get_world_location()-mount.get_world_location()
        assert max(abs(offset.x),abs(offset.y),abs(offset.z)) < 0.01, (model, 'grip')
        # The owning client's third-person rig is deliberately culled. Validate its
        # visible first-person accessories, and the remote's visible third-person ones.
        visible_prefix='first_person' if pawn.is_locally_controlled() else 'third_person'
        visible_mesh=pawn.get_editor_property(visible_prefix+'_weapon_mesh')
        for child, socket in [(visible_prefix+'_barrel_mesh','tag_barrel'),(visible_prefix+'_flash_mesh','tag_flash')]:
            part = pawn.get_editor_property(child)
            assert wp_unit(part.get_editor_property('relative_scale3d')), (model,child,'relative scale')
            delta = part.get_world_scale()-visible_mesh.get_socket_transform(socket).scale3d
            assert max(abs(delta.x),abs(delta.y),abs(delta.z)) < 0.001, (model,child,'socket scale')
        assert wp_unit(pawn.get_editor_property('first_person_weapon_mesh').get_editor_property('relative_scale3d'),0.55), 'FP scale changed'
        head_scale = body.get_editor_property('head_comp').get_editor_property('relative_scale3d').x
        expected = [t['scale'] for t in wp_entries[model]['tag_tracks']['tag_head'] if t]
        if native:
            assert wp_unit(rig.get_socket_transform('head').scale3d),(model,'rig head scale')
        else:
            assert min(expected)-0.001 <= head_scale <= max(expected)+0.001, (model,'head scale')
        row['worlds'].append({'world':pawn.get_path_name(), 'native':native, 'weapon_scale':mesh.get_world_scale().x, 'head_scale':head_scale})
    wp_state['results'].append(row)

def wp_tick(dt):
    try:
        now = unreal.GameplayStatics.get_time_seconds(wp_server)
        if now < wp_state['next']: return
        wp_state['next'] = now + 0.8
        if wp_state['pickup'] < len(wp_pickups):
            pos = wp_pickups[wp_state['pickup']].get_actor_location()
            pos.z = 100
            wp_target.set_actor_location(pos,False,False)
            wp_state['pickup'] += 1
            return
        if wp_state['case'] >= 0:
            i = wp_state['case']
            wp_sample(wp_models[i//8],wp_weapons[i%8])
        wp_state['case'] += 1
        if wp_state['case'] == len(wp_models)*8:
            wp_state['done'] = True
            wp_state['passed'] = True
            wp_close()
            return
        i = wp_state['case']
        wp_target.set_actor_location(unreal.Vector(330,0,100),False,False)
        if i%8 == 0: wp_pc.call_method('ServerSetCharacterModel',(wp_models[i//8],))
        wp_component.call_method('ServerSetWeaponIndex',(i%8,))
    except Exception:
        wp_state['error'] = traceback.format_exc()
        wp_close()

wp_handle = unreal.register_slate_post_tick_callback(wp_tick)
print('THIRD_PERSON_WEAPON_QA_STARTED')
