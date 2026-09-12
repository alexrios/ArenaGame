"""Apply the asset portion of the strict visual audit through Unreal Python.

Run stage_oa_maps.stage_map for installed maps first, then call the functions
below through MCP. Reimports only visual world meshes; keeps gameplay/collision
actors and backs up every changed package under Saved/VisualFixes/backups.
"""
import json
import os
import shutil
import sys
import unreal

PROJECT = unreal.Paths.project_dir()
OUT = os.path.join(PROJECT, 'Saved/VisualFixes')
EAL = unreal.EditorAssetLibrary
EAS = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
LES = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
TOOLS = unreal.AssetToolsHelpers.get_asset_tools()
sys.path.insert(0, os.path.join(PROJECT, 'Tools'))


def require_editor_idle():
    if unreal.EditorLevelLibrary.get_pie_worlds(False):
        raise RuntimeError('Stop PIE before repairing persistent assets.')


def backup(package, extension='.uasset'):
    relative = package.replace('/Game/', 'Content/', 1) + extension
    source = os.path.join(PROJECT, relative)
    target = os.path.join(OUT, 'backups', relative)
    if os.path.isfile(source) and not os.path.isfile(target):
        os.makedirs(os.path.dirname(target), exist_ok=True)
        shutil.copy2(source, target)
        print('BACKUP:', package)


def record(key, value):
    path = os.path.join(OUT, 'assets.json')
    data = json.load(open(path)) if os.path.isfile(path) else {}
    data[key] = value
    os.makedirs(OUT, exist_ok=True)
    with open(path, 'w') as handle:
        json.dump(data, handle, indent=2)


def reimport_world(name):
    require_editor_idle()
    package = f'/Game/Arena/OAMaps/{name.capitalize()}/SM_{name}_World'
    assert EAL.does_asset_exist(package), package
    backup(package)
    mesh = unreal.load_asset(package)
    materials = [m.copy() for m in mesh.get_editor_property('static_materials')]
    task = unreal.AssetImportTask()
    task.filename = os.path.join(PROJECT, 'Saved/OpenArena/staging_maps', name, 'World.glb')
    task.destination_path = package.rsplit('/', 1)[0]
    task.destination_name = package.rsplit('/', 1)[1]
    task.automated = True
    task.save = False
    task.replace_existing = True
    pipeline = unreal.InterchangeGenericAssetsPipeline()
    pipeline.mesh_pipeline.import_static_meshes = True
    pipeline.mesh_pipeline.import_skeletal_meshes = False
    pipeline.material_pipeline.import_materials = False
    pipeline.material_pipeline.texture_pipeline.import_textures = False
    stack = unreal.InterchangePipelineStackOverride()
    stack.add_pipeline(pipeline)
    task.options = stack
    TOOLS.import_asset_tasks([task])
    assert task.imported_object_paths, package
    mesh = unreal.load_asset(package)
    assert len(mesh.get_editor_property('static_materials')) == len(materials)
    mesh.set_editor_property('static_materials', materials)
    assert EAL.save_loaded_asset(mesh)
    print('MODIFIED:', package)
    record(name + '_world', {'package': package, 'materials_preserved': len(materials),
                            'source': task.filename, 'collision_mesh_reimported': False})


def repair_portrait():
    require_editor_idle()
    package = '/Game/Arena/OA/UI/Portraits/T_Portrait_Sorceress'
    if not EAL.does_asset_exist(package):
        # Default Sorceress uses drowbody/drowhead, also used by her blue variant.
        source = '/Game/Arena/OA/UI/Portraits/T_Portrait_Sorceress_Blue'
        assert EAL.duplicate_asset(source, package)
        assert EAL.save_asset(package)
        print('CREATED:', package)
    models = ('sarge', 'angelyss', 'kyonshi', 'major', 'gargoyle', 'liz', 'neko',
              'beret', 'assassin', 'smarine', 'sorceress')
    missing = [f'T_Portrait_{m.capitalize()}{suffix}' for m in models
               for suffix in ('', '_Red', '_Blue')
               if not EAL.does_asset_exist('/Game/Arena/OA/UI/Portraits/' + f'T_Portrait_{m.capitalize()}{suffix}')]
    assert not missing, missing
    record('portraits', {'checked': 33, 'missing': missing})


def point_light(label, position, color, intensity, radius):
    from RepairVisualPresentation import spawn
    actor = spawn(unreal.PointLight, 'Audit_' + label, position)
    comp = actor.get_component_by_class(unreal.PointLightComponent)
    comp.set_editor_property('mobility', unreal.ComponentMobility.MOVABLE)
    comp.set_editor_property('intensity_units', unreal.LightUnits.LUMENS)
    comp.set_intensity(intensity)
    comp.set_light_color(unreal.LinearColor(*color, 1))
    comp.set_editor_property('attenuation_radius', radius)
    comp.set_cast_shadows(False)
    comp.set_editor_property('specular_scale', 0.25)
    return actor


def repair_lighting(name):
    require_editor_idle()
    from q3bsp import read_bsp
    package = '/Game/Arena/Maps/OA/' + name
    backup(package, '.umap')
    assert LES.load_level(package)
    for actor in EAS.get_all_level_actors():
        if isinstance(actor, unreal.DirectionalLight):
            comp = actor.get_component_by_class(unreal.DirectionalLightComponent)
            comp.set_intensity(1.0)
            comp.set_light_color(unreal.LinearColor(1.0, 0.9, 0.78, 1))
            comp.set_editor_property('specular_scale', 0.3)
        elif isinstance(actor, unreal.SkyLight):
            comp = actor.get_component_by_class(unreal.SkyLightComponent)
            comp.set_intensity(0.45)
            comp.set_light_color(unreal.LinearColor(1.0, 0.82, 0.64, 1))
    bsp = read_bsp(os.path.join(PROJECT, 'Saved/OpenArena/assets/maps', name + '.bsp'))
    lights = [e for e in bsp['entities'] if e.get('classname') == 'light' and 'origin' in e]
    count = 0
    for i, entity in enumerate(lights):
        x, y, z = (float(v) for v in entity['origin'].split())
        color = tuple(float(v) for v in entity.get('_color', '1 1 1').split())
        power = float(entity.get('light', '300'))
        point_light(f'{name}_{i}', (x * 3.125, -y * 3.125, z * 3.125), color,
                    max(3, min(18, power * 0.012)), max(650, min(1800, power * 2)))
        count += 1
    if not lights:
        # Aggressor strips its compiler lights; warm fill at its three playable tiers.
        for i, pos in enumerate([(-1800, -600, 750), (1900, -1100, 750), (200, -200, 1300),
                                 (-800, 1050, 180), (-2000, -1000, 180), (625, 75, 780)]):
            point_light(f'{name}_{i}', pos, (1.0, 0.82, 0.53), 12, 1500)
            count += 1
    assert LES.save_current_level()
    print('MODIFIED LIGHTING:', package)
    record(name + '_lighting', {'fill_lights': count, 'sun_intensity': 1.0, 'sky_intensity': 0.45})


def gameplay_snapshot():
    result = {}
    for actor in EAS.get_all_level_actors():
        label = actor.get_actor_label()
        if label.startswith('Visual_'):
            continue
        if isinstance(actor, (unreal.StaticMeshActor, unreal.PlayerStart)) or actor.get_class().get_name().startswith('Arena'):
            loc, rot, scale = actor.get_actor_location(), actor.get_actor_rotation(), actor.get_actor_scale3d()
            result[label] = [actor.get_class().get_name(), [loc.x, loc.y, loc.z],
                             [rot.pitch, rot.yaw, rot.roll], [scale.x, scale.y, scale.z]]
    return result


def dress_ctf():
    require_editor_idle()
    from RepairVisualPresentation import build_materials, decoration, spawn
    package = '/Game/Arena/Maps/CTF_Face'
    backup(package, '.umap')
    assert LES.load_level(package)
    before = gameplay_snapshot()
    mats = build_materials()
    # Structural foundations and remote towers give the arena a readable silhouette.
    decoration('Audit_Foundation', (0, 0, -230), (12000, 4000, 280), mats['Steel'])
    for y in (-1, 1):
        for x in range(-4800, 4801, 1600):
            decoration(f'Audit_UnderRib_{x}_{y}', (x, y * 1940, -260), (140, 120, 360), mats['Floor'])
            decoration(f'Audit_LaneInset_{x}_{y}', (x, y * 2200, 51.5), (850, 70, 2), mats['Steel'])
    for side, team, accent in [(-1, 'Red', 'RedLight'), (1, 'Blue', 'Cyan')]:
        decoration(f'Audit_{team}_Foundation', (side * 6450, 0, -160), (1100, 4500, 260), mats['Steel'])
        for y in (-1, 1):
            for level, width in [(0, 520), (1, 360), (2, 240)]:
                decoration(f'Audit_{team}_Tower_{y}_{level}', (side * 6500, y * 1800, 300 if level == 0 else 450 + level * 600),
                           (width, width, 900 if level == 0 else 600), mats['Steel'])
                decoration(f'Audit_{team}_Beacon_{y}_{level}', (side * 6500 - side * (width / 2 + 2), y * 1800, 470 + level * 600),
                           (8, width * 0.45, 380), mats[accent])
            decoration(f'Audit_{team}_Brace_{y}', (side * 6500, y * 1800, 1400), (160, 900, 120), mats['Floor'])
        decoration(f'Audit_{team}_RearWall', (side * 6400, 0, 360), (160, 2900, 800), mats['Steel'])
        decoration(f'Audit_{team}_RearBand', (side * 6305, 0, 230), (12, 2700, 80), mats[accent])
        decoration(f'Audit_{team}_Crown', (side * 6500, 0, 1700), (250, 4100, 180), mats['Floor'])
        # Side strips sit on the existing base and do not obscure routes/items.
        for y in (-570, 570):
            decoration(f'Audit_{team}_BaseInset_{y}', (side * 5200, y, 52), (1150, 160, 2), mats['Steel'])
            decoration(f'Audit_{team}_BaseLine_{y}', (side * 5200, y, 54), (850, 12, 2), mats[accent])
        sign = spawn(unreal.TextRenderActor, 'Audit_' + team + '_Sign', (side * 6280, 0, 500),
                     unreal.Rotator(pitch=0, yaw=0 if side == -1 else 180, roll=0))
        text = sign.get_component_by_class(unreal.TextRenderComponent)
        text.set_text(team.upper())
        text.set_world_size(140)
        text.set_horizontal_alignment(unreal.HorizTextAligment.EHTA_CENTER)
        text.set_text_render_color(unreal.Color(r=255, g=110, b=70, a=255) if side == -1 else unreal.Color(r=75, g=200, b=255, a=255))
        for y in (-400, 400):
            point_light(f'{team}_BaseFill_{y}', (side * 5200, y, 420), (1.0, 0.92, 0.83), 1000, 1700)
    for actor in EAS.get_all_level_actors():
        if isinstance(actor, unreal.SkyLight):
            comp = actor.get_component_by_class(unreal.SkyLightComponent)
            comp.set_intensity(2.0)
            comp.set_editor_property('lower_hemisphere_is_black', False)
            comp.set_light_color(unreal.LinearColor(1, 0.9, 0.78, 1))
        elif isinstance(actor, unreal.DirectionalLight):
            comp = actor.get_component_by_class(unreal.DirectionalLightComponent)
            comp.set_intensity(3.5)
            comp.set_editor_property('specular_scale', 0.4)
    after = gameplay_snapshot()
    assert before == after, 'Gameplay transforms changed during dressing'
    assert LES.save_current_level()
    count = sum(a.get_actor_label().startswith('Visual_Audit_') for a in EAS.get_all_level_actors())
    print('MODIFIED PRESENTATION:', package, count)
    record('ctf_presentation', {'decorations': count, 'gameplay_transforms_preserved': len(before)})


if __name__ == '__main__':
    repair_portrait()
    for map_name in ('oa_bases3', 'aggressor'):
        reimport_world(map_name)
        repair_lighting(map_name)
    dress_ctf()
    LES.load_level('/Game/Arena/Maps/L_MainMenu')
