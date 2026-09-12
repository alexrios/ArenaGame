"""Create an isolated, playable gallery for all repaired OA characters.

Run in Unreal Python. It only creates/updates L_CharacterRepairReview.
"""
import json
from pathlib import Path
import unreal

LEVEL = '/Game/Arena/Maps/L_CharacterRepairReview'
PROJECT = Path(unreal.Paths.project_dir())
manifest = json.loads((PROJECT / 'Saved/CharacterRepair/manifest.json').read_text())
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
eal = unreal.EditorAssetLibrary
if eal.does_asset_exist(LEVEL):
    assert les.load_level(LEVEL)
    for actor in eas.get_all_level_actors():
        if actor.get_actor_label().startswith('Repair_'):
            eas.destroy_actor(actor)
else:
    assert les.new_level(LEVEL)


def spawn(cls, label, loc, rot=unreal.Rotator()):
    actor = eas.spawn_actor_from_class(cls, unreal.Vector(*loc), rot)
    actor.set_actor_label('Repair_' + label)
    return actor


cube = unreal.load_asset('/Engine/BasicShapes/Cube')
floor = spawn(unreal.StaticMeshActor, 'Floor', (-180, 0, -25))
floor.static_mesh_component.set_static_mesh(cube)
floor.set_actor_scale3d(unreal.Vector(18, 18, 0.5))
sun = spawn(unreal.DirectionalLight, 'Key', (0, 0, 700), unreal.Rotator(pitch=-45, yaw=160, roll=0))
sun.get_component_by_class(unreal.DirectionalLightComponent).set_editor_property('intensity', 3.0)
sky = spawn(unreal.SkyLight, 'Fill', (0, 0, 500))
sky.get_component_by_class(unreal.SkyLightComponent).set_editor_property('real_time_capture', True)
spawn(unreal.SkyAtmosphere, 'Atmosphere', (0, 0, 0))
world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
world.get_world_settings().set_editor_property('default_game_mode', unreal.GameModeBase)

for index, entry in enumerate(manifest['players']):
    model = entry['model']
    name = model.capitalize()
    x, y = -(index // 6) * 340, (index % 6 - 2.5) * 230
    actor = spawn(unreal.ArenaCharacter, model, (x, y, 90))
    actor.set_editor_property('tags', ['CharacterRepair', model])
    data = unreal.load_asset(f'/Game/Arena/OA/Players/{name}/PMD_{name}')
    body = actor.get_editor_property('md3_body_component')
    body.set_model(data)
    actor.get_editor_property('mesh').set_visibility(False)
    lower = body.get_editor_property('lower_comp')
    upper = body.get_editor_property('upper_comp')
    head = body.get_editor_property('head_comp')
    idle, stand = entry['anims']['LEGS_IDLE']['first'], entry['anims']['TORSO_STAND']['first']
    for comp, frame in [(lower, idle), (upper, stand)]:
        comp.set_update_animation_in_editor(True)
        comp.clear_morph_targets()
        comp.set_morph_target(f'frame_{frame:04d}', 1.0)
    upper.set_relative_transform(data.get_editor_property('tag_torso').get_editor_property('frames')[idle], False, True)
    head.set_relative_transform(data.get_editor_property('tag_head').get_editor_property('frames')[stand], False, True)
    weapon_pose = data.get_editor_property('tag_weapon').get_editor_property('frames')[stand].copy()
    weapon_pose.scale3d = unreal.Vector(1, 1, 1)  # Match the runtime's weapon-only scale normalization.
    body.get_weapon_attach().set_relative_transform(weapon_pose, False, True)
    weapon = actor.get_editor_property('third_person_weapon_mesh')
    weapon_path = '/Game/Arena/OA/Weapons/SM_W_Machinegun'
    if eal.does_asset_exist(weapon_path):
        weapon.set_static_mesh(unreal.load_asset(weapon_path))
        weapon.attach_to_component(body.get_weapon_attach(), 'None', unreal.AttachmentRule.SNAP_TO_TARGET, unreal.AttachmentRule.SNAP_TO_TARGET, unreal.AttachmentRule.SNAP_TO_TARGET, False)
    label = spawn(unreal.TextRenderActor, model + '_Label', (x + 70, y - 65, 5), unreal.Rotator(0, 0, 0))
    label.text_render.set_text(model.upper())
    label.text_render.set_world_size(14)

spawn(unreal.PlayerStart, 'Start', (600, 0, 100), unreal.Rotator(pitch=0, yaw=180, roll=0))
camera = spawn(unreal.CameraActor, 'Camera', (1250, -300, 580))
rotation = unreal.MathLibrary.find_look_at_rotation(camera.get_actor_location(), unreal.Vector(-160, 0, 100))
camera.set_actor_rotation(rotation, False)
camera.camera_component.set_field_of_view(65)
unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).set_level_viewport_camera_info(camera.get_actor_location(), rotation)
assert les.save_current_level()
unreal.log('[CharacterRepair] Gallery saved: ' + LEVEL)
