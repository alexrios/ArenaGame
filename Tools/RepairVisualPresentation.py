"""Repair existing map rotations and apply reversible arena/menu dressing.

Only Visual_* decorations are replaced. Existing gameplay geometry, collision,
pickups and player starts keep their positions. Menu preview pieces are hidden,
not deleted. Run functions from Unreal Python after RestoreOAVisualAssets.py.
"""
import json
import os
import re
import sys
import unreal

PROJECT = unreal.Paths.project_dir()
EAL = unreal.EditorAssetLibrary
MEL = unreal.MaterialEditingLibrary
TOOLS = unreal.AssetToolsHelpers.get_asset_tools()
LES = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
EAS = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
DEST = '/Game/Arena/Materials'


def expression(mat, cls):
    return MEL.create_material_expression(mat, cls, 0, 0)


def constant(mat, value):
    node = expression(mat, unreal.MaterialExpressionConstant)
    node.r = value
    return node


def vector(mat, value):
    node = expression(mat, unreal.MaterialExpressionConstant3Vector)
    node.constant = unreal.LinearColor(*value, 1)
    return node


def connect(a, output, b, input_name):
    assert MEL.connect_material_expressions(a, output, b, input_name), input_name


def build_materials():
    materials = {}
    for name, tint, texture, glow in [
        ('Floor', (0.55, 0.62, 0.72), 'evil8_floor/e8clangfloor01.jpg', 0),
        ('Steel', (0.24, 0.30, 0.39), 'evil8_floor/e8cretefloor01b.jpg', 0),
        ('Red', (0.65, 0.09, 0.045), 'evil8_floor/e8clangfloor01.jpg', 0),
        ('Blue', (0.05, 0.24, 0.65), 'evil8_floor/e8clangfloor01.jpg', 0),
        ('Amber', (1.0, 0.38, 0.055), None, 1.4),
        ('Cyan', (0.03, 0.65, 1.0), None, 1.4),
        ('RedLight', (1.0, 0.08, 0.025), None, 1.4),
    ]:
        asset_name = 'M_Arena_' + name
        path = DEST + '/' + asset_name
        mat = unreal.load_asset(path) if EAL.does_asset_exist(path) else None
        if mat is None:
            mat = TOOLS.create_asset(asset_name, DEST, unreal.Material, unreal.MaterialFactoryNew())
            color = vector(mat, tint)
            result, output = color, ''
            if texture:
                tex_name = 'T_Arena_' + name
                tex_path = DEST + '/Textures/' + tex_name
                if not EAL.does_asset_exist(tex_path):
                    task = unreal.AssetImportTask()
                    task.filename = os.path.join(PROJECT, 'Saved/OpenArena/assets/textures', texture)
                    task.destination_path = DEST + '/Textures'
                    task.destination_name = tex_name
                    task.automated = True
                    task.save = True
                    TOOLS.import_asset_tasks([task])
                tex = unreal.load_asset(tex_path)
                assert tex, tex_path
                tex_obj = expression(mat, unreal.MaterialExpressionTextureObject)
                tex_obj.texture = tex
                world = expression(mat, unreal.MaterialExpressionMaterialFunctionCall)
                world.set_material_function(unreal.load_asset('/Engine/Functions/Engine_MaterialFunctions01/Texturing/WorldAlignedTexture'))
                connect(tex_obj, '', world, 'TextureObject')
                connect(vector(mat, (240, 240, 240)), '', world, 'TextureSize')
                result = expression(mat, unreal.MaterialExpressionMultiply)
                connect(world, 'XYZ Texture', result, 'A')
                connect(color, '', result, 'B')
            MEL.connect_material_property(result, output, unreal.MaterialProperty.MP_BASE_COLOR)
            MEL.connect_material_property(constant(mat, 0.78), '', unreal.MaterialProperty.MP_ROUGHNESS)
            if glow:
                emit = expression(mat, unreal.MaterialExpressionMultiply)
                connect(color, '', emit, 'A')
                connect(constant(mat, glow), '', emit, 'B')
                MEL.connect_material_property(emit, '', unreal.MaterialProperty.MP_EMISSIVE_COLOR)
            MEL.layout_material_expressions(mat)
            MEL.recompile_material(mat)
            EAL.save_loaded_asset(mat)
        materials[name] = mat
    fx_path = DEST + '/M_CombatFX'
    mat = unreal.load_asset(fx_path) if EAL.does_asset_exist(fx_path) else None
    if mat is None or MEL.get_material_property_input_node(mat, unreal.MaterialProperty.MP_EMISSIVE_COLOR) is None:
        mat = mat or TOOLS.create_asset('M_CombatFX', DEST, unreal.Material, unreal.MaterialFactoryNew())
        MEL.delete_all_material_expressions(mat)
        mat.set_editor_property('blend_mode', unreal.BlendMode.BLEND_ADDITIVE)
        mat.set_editor_property('shading_model', unreal.MaterialShadingModel.MSM_UNLIT)
        mat.set_editor_property('used_with_instanced_static_meshes', True)
        color = expression(mat, unreal.MaterialExpressionVectorParameter)
        color.set_editor_property('parameter_name', 'Color')
        color.set_editor_property('default_value', unreal.LinearColor(1, 0.35, 0.08, 1))
        fade = expression(mat, unreal.MaterialExpressionScalarParameter)
        fade.set_editor_property('parameter_name', 'Fade')
        fade.set_editor_property('default_value', 1)
        fresnel = expression(mat, unreal.MaterialExpressionFresnel)
        edge = expression(mat, unreal.MaterialExpressionOneMinus)
        connect(fresnel, '', edge, '')
        soft = expression(mat, unreal.MaterialExpressionMultiply)
        connect(edge, '', soft, 'A')
        connect(fade, '', soft, 'B')
        emit = expression(mat, unreal.MaterialExpressionMultiply)
        connect(color, '', emit, 'A')
        connect(soft, '', emit, 'B')
        gain = expression(mat, unreal.MaterialExpressionMultiply)
        connect(emit, '', gain, 'A')
        connect(constant(mat, 3), '', gain, 'B')
        MEL.connect_material_property(gain, '', unreal.MaterialProperty.MP_EMISSIVE_COLOR)
        MEL.layout_material_expressions(mat)
        MEL.recompile_material(mat)
        EAL.save_loaded_asset(mat)
    sky_path = DEST + '/M_Arena_Sky'
    sky = unreal.load_asset(sky_path) if EAL.does_asset_exist(sky_path) else None
    if sky is None or MEL.get_material_property_input_node(sky, unreal.MaterialProperty.MP_EMISSIVE_COLOR) is None:
        if sky is None:
            sky = TOOLS.create_asset('M_Arena_Sky', DEST, unreal.Material, unreal.MaterialFactoryNew())
        MEL.delete_all_material_expressions(sky)
        sky.set_editor_property('shading_model', unreal.MaterialShadingModel.MSM_UNLIT)
        sky.set_editor_property('two_sided', True)
        sky.set_editor_property('is_sky', True)
        view = expression(sky, unreal.MaterialExpressionCameraVectorWS)
        z = expression(sky, unreal.MaterialExpressionComponentMask)
        for channel in ('r', 'g', 'a'):
            z.set_editor_property(channel, False)
        z.set_editor_property('b', True)
        connect(view, '', z, '')
        def multiply(a, b):
            node = expression(sky, unreal.MaterialExpressionMultiply)
            connect(a, '', node, 'A')
            connect(b, '', node, 'B')
            return node
        half = multiply(z, constant(sky, -0.5))
        alpha = expression(sky, unreal.MaterialExpressionAdd)
        connect(half, '', alpha, 'A')
        connect(constant(sky, 0.5), '', alpha, 'B')
        base = expression(sky, unreal.MaterialExpressionLinearInterpolate)
        connect(vector(sky, (0.015, 0.03, 0.065)), '', base, 'A')
        connect(vector(sky, (0.025, 0.075, 0.16)), '', base, 'B')
        connect(alpha, '', base, 'Alpha')
        # Gaussian-shaped haze: a continuous value AND slope at the horizon.
        haze = expression(sky, unreal.MaterialExpressionPower)
        connect(constant(sky, 2), '', haze, 'Base')
        connect(multiply(multiply(z, z), constant(sky, -12)), '', haze, 'Exp')
        color = expression(sky, unreal.MaterialExpressionLinearInterpolate)
        connect(base, '', color, 'A')
        connect(vector(sky, (0.18, 0.28, 0.42)), '', color, 'B')
        connect(haze, '', color, 'Alpha')
        MEL.connect_material_property(color, '', unreal.MaterialProperty.MP_EMISSIVE_COLOR)
        MEL.layout_material_expressions(sky)
        MEL.recompile_material(sky)
        EAL.save_loaded_asset(sky)
    materials['Sky'] = sky
    return materials


def spawn(cls, label, location, rotation=None):
    full_label = 'Visual_' + label
    actor = next((a for a in EAS.get_all_level_actors() if a.get_actor_label() == full_label), None)
    if actor is None:
        actor = EAS.spawn_actor_from_class(cls, unreal.Vector(*location), rotation or unreal.Rotator())
        actor.set_actor_label(full_label)
    else:
        assert isinstance(actor, cls), full_label
        actor.set_actor_location(unreal.Vector(*location), False, False)
        actor.set_actor_rotation(rotation or unreal.Rotator(), False)
    return actor


def decoration(label, location, size, material, shape='Cube'):
    actor = spawn(unreal.StaticMeshActor, label, location)
    comp = actor.static_mesh_component
    comp.set_static_mesh(unreal.load_asset('/Engine/BasicShapes/' + shape))
    comp.set_material(0, material)
    # Persist the profile as well: BlockAll can restore collision on level reload.
    comp.set_collision_profile_name('NoCollision')
    comp.set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION)
    comp.set_cast_shadow(False)
    actor.set_actor_scale3d(unreal.Vector(*(s / 100 for s in size)))
    return actor


def clear_decorations():
    for actor in list(EAS.get_all_level_actors()):
        if actor.get_actor_label().startswith('Visual_'):
            EAS.destroy_actor(actor)


def lighting(menu=False):
    actors = EAS.get_all_level_actors()
    suns = [a for a in actors if isinstance(a, unreal.DirectionalLight)]
    sun = suns[0] if suns else spawn(unreal.DirectionalLight, 'Sun', (0, 0, 1500))
    sun.set_actor_rotation(unreal.Rotator(pitch=-45, yaw=160 if menu else 30, roll=0), False)
    component = sun.get_component_by_class(unreal.DirectionalLightComponent)
    component.set_editor_property('mobility', unreal.ComponentMobility.MOVABLE)
    component.set_editor_property('intensity', 4 if menu else 6)
    skies = [a for a in actors if isinstance(a, unreal.SkyLight)]
    sky = skies[0] if skies else spawn(unreal.SkyLight, 'Sky', (0, 0, 1000))
    component = sky.get_component_by_class(unreal.SkyLightComponent)
    component.set_editor_property('mobility', unreal.ComponentMobility.MOVABLE)
    component.set_editor_property('real_time_capture', True)
    component.set_editor_property('intensity', 1.3)
    if not any(isinstance(a, unreal.SkyAtmosphere) for a in actors):
        spawn(unreal.SkyAtmosphere, 'Atmosphere', (0, 0, 0))
    if not menu:
        # The old fog/planet boundary produced a flat lower hemisphere. Keep the
        # former actor available but disable it, and use a continuous sky dome.
        for actor in actors:
            if actor.get_actor_label() == 'Visual_HorizonFog':
                actor.get_component_by_class(unreal.ExponentialHeightFogComponent).set_editor_property('fog_density', 0)
        decoration('SkyDome', (0, 0, 0), (200000, 200000, 200000),
                   unreal.load_asset(DEST + '/M_Arena_Sky'), 'Sphere')
    post = spawn(unreal.PostProcessVolume, 'Exposure', (0, 0, 0))
    post.set_editor_property('unbound', True)
    settings = post.get_editor_property('settings')
    # Positive luminance also works when extended EV100 exposure is disabled.
    for name, value in [('auto_exposure_min_brightness', 1), ('auto_exposure_max_brightness', 1),
                        ('auto_exposure_bias', 0), ('bloom_intensity', 0.25)]:
        settings.set_editor_property('override_' + name, True)
        settings.set_editor_property(name, value)
    post.set_editor_property('settings', settings)


def repair_map_rotations():
    data = json.load(open(os.path.join(PROJECT, 'Saved/OpenArena/staging_maps/manifest_maps.json')))
    # The aggregate manifest may contain only the last staged map. Recover the
    # original entity angles for other installed levels directly from their BSP.
    sys.path.insert(0, os.path.join(PROJECT, 'Tools'))
    from q3bsp import read_bsp
    for path in EAL.list_assets('/Game/Arena/Maps/OA', recursive=True):
        name = path.rsplit('/', 1)[-1].split('.')[0]
        if name in data['maps']:
            continue
        source = os.path.join(PROJECT, 'Saved/OpenArena/assets/maps', name + '.bsp')
        if not os.path.isfile(source):
            continue
        entities = read_bsp(source)['entities']
        for entity in entities:
            if 'origin' in entity:
                x, y, z = map(float, entity['origin'].split())
                entity['location_ue'] = [x * 3.125, -y * 3.125, z * 3.125]
            entity['yaw_ue'] = -float(entity.get('angle', 0))
        data['maps'][name] = {'entities': entities}
    teams = {'team_CTF_redplayer', 'team_CTF_redspawn', 'team_CTF_blueplayer', 'team_CTF_bluespawn'}
    report = {}
    for name, entry in data['maps'].items():
        path = '/Game/Arena/Maps/OA/' + name
        if not EAL.does_asset_exist(path):
            continue
        assert LES.load_level(path)
        actors = {a.get_actor_label(): a for a in EAS.get_all_level_actors()}
        expected = {}
        starts = [e for e in entry['entities'] if (e.get('classname') in teams or e.get('classname') in ('info_player_deathmatch', 'info_player_start')) and 'location_ue' in e]
        for i, entity in enumerate(starts):
            expected['Start_' + str(i)] = entity.get('yaw_ue', 0)
        targets = {e['target'] for e in entry['entities'] if e.get('classname') == 'trigger_teleport' and e.get('target')}
        for entity in entry['entities']:
            if entity.get('targetname') in targets and 'location_ue' in entity:
                expected['TeleportDest_' + entity['targetname']] = entity.get('yaw_ue', 0)
        changes = []
        for label, yaw in expected.items():
            actor = actors.get(label)
            assert actor, (name, label)
            actor.set_actor_rotation(unreal.Rotator(pitch=0, yaw=yaw, roll=0), False)
            rotation = actor.get_actor_rotation()
            error = (rotation.yaw - yaw + 180) % 360 - 180
            assert abs(rotation.pitch) < 0.01 and abs(rotation.roll) < 0.01 and abs(error) < 0.01
            changes.append({'label': label, 'yaw': yaw})
        assert LES.save_current_level()
        report[name] = changes
    with open(os.path.join(PROJECT, 'Saved/VisualRepair/map_rotations.json'), 'w') as f:
        json.dump(report, f, indent=2)
    return {k: len(v) for k, v in report.items()}


def dress_arena(path, materials=None):
    assert EAL.does_asset_exist(path), path
    mats = materials or build_materials()
    assert LES.load_level(path)
    count = 0
    for actor in list(EAS.get_all_level_actors()):
        label = actor.get_actor_label()
        if label.startswith('Visual_') or not isinstance(actor, (unreal.StaticMeshActor, unreal.ArenaJumpPad, unreal.ArenaMoverPlatform)):
            continue
        material = mats['Red' if 'Red' in label else 'Blue' if 'Blue' in label else 'Steel' if 'Cover' in label else 'Floor']
        for comp in actor.get_components_by_class(unreal.StaticMeshComponent):
            if comp.static_mesh:
                for i in range(comp.get_num_materials()):
                    comp.set_material(i, material)
                count += 1
        # Platform markings are flush, non-colliding, and never narrow a route.
        if isinstance(actor, unreal.StaticMeshActor):
            center, extent = actor.get_actor_bounds(False)
            glow = mats['RedLight' if 'Red' in label else 'Cyan' if 'Blue' in label else 'Amber']
            for side in (-1, 1):
                decoration(label + f'_EdgeX{side}', (center.x, center.y + side * (extent.y - 24), center.z + extent.z + 1.5),
                           (max(16, extent.x * 2 - 32), 16, 2), glow)
                decoration(label + f'_EdgeY{side}', (center.x + side * (extent.x - 24), center.y, center.z + extent.z + 1.5),
                           (16, max(16, extent.y * 2 - 64), 2), glow)
        elif isinstance(actor, unreal.ArenaJumpPad):
            comp = actor.get_component_by_class(unreal.StaticMeshComponent)
            comp.set_material(0, mats['Cyan'])
    lighting()
    assert LES.save_current_level()
    return {'map': path, 'meshes_dressed': count}


def mark_menu_reference_actors():
    """Retain the original parts for authoring without cooking hidden preview rigs."""
    labels = []
    for actor in EAS.get_all_level_actors():
        if re.fullmatch(r'[a-z]+_(lower|upper|head)', actor.get_actor_label()):
            actor.set_actor_hidden_in_game(True)
            actor.set_is_temporarily_hidden_in_editor(True)
            actor.set_editor_property('is_editor_only_actor', True)
            labels.append(actor.get_actor_label())
    return sorted(labels)


def refresh_menu_characters():
    """Upgrade just the existing menu figures; preserve camera, lighting and dressing."""
    from RepairStrictVisualAssets import require_editor_idle
    require_editor_idle()
    assert LES.load_level('/Game/Arena/Maps/L_MainMenu')
    references = mark_menu_reference_actors()
    actors = {a.get_actor_label(): a for a in EAS.get_all_level_actors()}
    figures = []
    for model in ('sarge', 'angelyss'):
        actor = actors['Visual_Menu_' + model]
        data = unreal.load_asset('/Game/Arena/OA/Players/' + model.capitalize() + '/PMD_' + model.capitalize())
        assert data, model
        body = actor.get_editor_property('md3_body_component')
        body.set_model(data)
        body.set_first_person_hidden(False)
        rig = body.get_editor_property('rig_comp')
        assert rig.get_skeletal_mesh_asset(), 'Import native rigs and enable Arena.Visual.NativeRig first'
        assert not body.get_editor_property('lower_comp').get_skeletal_mesh_asset()
        assert not body.get_editor_property('upper_comp').get_skeletal_mesh_asset()
        rig.set_update_animation_in_editor(True)
        figures.append({'actor': actor.get_actor_label(), 'rig': rig.get_skeletal_mesh_asset().get_path_name()})
    assert LES.save_current_level()
    return {'editor_only_references': references, 'figures': figures}


def repair_menu(materials=None):
    mats = materials or build_materials()
    assert LES.load_level('/Game/Arena/Maps/L_MainMenu')
    clear_decorations()
    mark_menu_reference_actors()
    decoration('MenuFloor', (0, 0, -15), (2200, 2400, 30), mats['Steel'])
    decoration('MenuBack', (-450, 0, 260), (30, 2400, 550), mats['Steel'])
    manifest_path = os.path.join(PROJECT, 'Saved/CharacterRepair/manifest.json')
    if not os.path.isfile(manifest_path):
        manifest_path = os.path.join(PROJECT, 'Saved/OpenArena/staging/manifest.json')
    manifest = json.load(open(manifest_path))
    entries = {p['model']: p for p in manifest['players']}
    for model, y, accent in [('sarge', -310, 'Amber'), ('angelyss', 310, 'Cyan')]:
        decoration(model + '_Plinth', (0, y, 8), (220, 220, 16), mats['Floor'], 'Cylinder')
        decoration(model + '_Rim', (0, y, 1), (235, 235, 3), mats[accent], 'Cylinder')
        actor = spawn(unreal.ArenaCharacter, 'Menu_' + model, (0, y, 106))
        actor.set_actor_enable_collision(False)
        actor.set_editor_property('auto_possess_ai', unreal.AutoPossessAI.DISABLED)
        body = actor.get_editor_property('md3_body_component')
        name = model.capitalize()
        data = unreal.load_asset(f'/Game/Arena/OA/Players/{name}/PMD_{name}')
        body.set_model(data)
        actor.get_editor_property('mesh').set_visibility(False)
        rig = body.get_editor_property('rig_comp')
        if rig.get_skeletal_mesh_asset():
            rig.set_update_animation_in_editor(True)
            continue
        entry = entries[model]
        idle, stand = entry['anims']['LEGS_IDLE']['first'], entry['anims']['TORSO_STAND']['first']
        lower, upper, head = [body.get_editor_property(part + '_comp') for part in ('lower', 'upper', 'head')]
        for comp, frame in [(lower, idle), (upper, stand)]:
            comp.set_update_animation_in_editor(True)
            comp.clear_morph_targets()
            comp.set_morph_target(f'frame_{frame:04d}', 1)
        upper.set_relative_transform(data.get_editor_property('tag_torso').get_editor_property('frames')[idle], False, True)
        head.set_relative_transform(data.get_editor_property('tag_head').get_editor_property('frames')[stand], False, True)
        weapon_pose = data.get_editor_property('tag_weapon').get_editor_property('frames')[stand].copy()
        weapon_pose.scale3d = unreal.Vector(1, 1, 1)  # Match the runtime's weapon-only scale normalization.
        body.get_weapon_attach().set_relative_transform(weapon_pose, False, True)
    camera = spawn(unreal.CameraActor, 'MenuCamera', (950, 0, 270))
    camera.set_editor_property('tags', ['ArenaMenuCamera'])
    rotation = unreal.MathLibrary.find_look_at_rotation(camera.get_actor_location(), unreal.Vector(0, 0, 105))
    camera.set_actor_rotation(rotation, False)
    camera.camera_component.set_field_of_view(55)
    camera.camera_component.set_editor_property('constrain_aspect_ratio', False)
    lighting(menu=True)
    unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).set_level_viewport_camera_info(camera.get_actor_location(), rotation)
    assert LES.save_current_level()
    return 'MENU_PASS'


if __name__ == '__main__':
    os.makedirs(os.path.join(PROJECT, 'Saved/VisualRepair'), exist_ok=True)
    mats = build_materials()
    unreal.log(str(repair_map_rotations()))
    for path in ['/Game/Arena/Maps/DM_Crossfire', '/Game/Arena/Maps/CTF_Face']:
        unreal.log(str(dress_arena(path, mats)))
    unreal.log(repair_menu(mats))
    unreal.log('[VisualRepair] PRESENTATION_PASS')
