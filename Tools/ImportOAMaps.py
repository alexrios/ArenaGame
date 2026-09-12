"""Import staged Q3 maps into /Game/Arena/OAMaps/<Map> + a playable level at
/Game/Arena/Maps/OA/<map>. Headless, per-map idempotent (deletes only that
map's OAMaps folder + level, never /Game/Arena/OA which ImportOAAssets.py owns).

Run AFTER Tools/stage_oa_maps.py:
  UnrealEditor-Cmd.exe <uproject> -ExecutePythonScript="Tools/ImportOAMaps.py" -mapname=aggressor
or edit MAPS below and run with no args to batch multiple maps.
"""
import json
import os
import sys
import unreal

STAGING = r'X:\ue5-projects\ArenaGame\Saved\OpenArena\staging_maps'
ASSETS = r'X:\ue5-projects\ArenaGame\Saved\OpenArena\assets'
SHARED_ROOT = '/Game/Arena/OAMaps/Shared'
LEVEL_ROOT = '/Game/Arena/Maps/OA'

# Q3 classname -> native UArenaID_* item/weapon definition class (no asset
# load - these are C++ CDOs, referenced directly as unreal.<ClassName>).
ITEM_CLASS_BY_ENTITY = {
    'item_health_small': 'ArenaID_Health5',
    'item_health': 'ArenaID_Health25',
    'item_health_large': 'ArenaID_Health50',
    'item_health_mega': 'ArenaID_MegaHealth',
    'item_armor_shard': 'ArenaID_ArmorShard',
    'item_armor_combat': 'ArenaID_YellowArmor',
    'item_armor_body': 'ArenaID_RedArmor',
    'ammo_bullets': 'ArenaID_AmmoBullets',
    'ammo_shells': 'ArenaID_AmmoShells',
    'ammo_grenades': 'ArenaID_AmmoGrenades',
    'ammo_rockets': 'ArenaID_AmmoRockets',
    'ammo_lightning': 'ArenaID_AmmoLightning',
    'ammo_slugs': 'ArenaID_AmmoSlugs',
    'ammo_cells': 'ArenaID_AmmoCells',
    'weapon_shotgun': 'ArenaID_WeaponShotgun',
    'weapon_grenadelauncher': 'ArenaID_WeaponGrenadeLauncher',
    'weapon_rocketlauncher': 'ArenaID_WeaponRocketLauncher',
    'weapon_lightning': 'ArenaID_WeaponLightningGun',
    'weapon_railgun': 'ArenaID_WeaponRailgun',
    'weapon_plasmagun': 'ArenaID_WeaponPlasmaGun',
    'item_quad': 'ArenaID_Quad',
    'item_haste': 'ArenaID_Haste',
    'item_regen': 'ArenaID_Regen',
}

# Q3 entity classnames that are recognized but deliberately NOT spawned -
# unimplemented game-mode features (no Domination/Overload game mode exists;
# no ambient-sound-emitter, interactive door/button, or Team Arena powerup
# [enviro/invis/doubler/guard] actor exists yet; target_location is cosmetic
# HUD location-name text, not gameplay), logged so gaps stay visible rather
# than silently vanishing (same policy as the map-bounds safety net notes).
UNSUPPORTED_ENTITY_CLASSES = {
    'target_speaker', 'domination_point', 'target_location',
    'team_redobelisk', 'team_blueobelisk', 'team_neutralobelisk',
    'team_CTF_neutralflag', 'func_button', 'func_door',
    'item_enviro', 'item_invis', 'item_doubler', 'item_guard',
}

# Team-specific spawn classnames -> PlayerStart tag (read by
# ArenaTeamGameMode/ArenaCTFGameMode's spawn-point filtering, same convention
# CreateCTFArena.py already uses by hand: RedStart tags=["Team0"]).
TEAM_SPAWN_TAG = {
    'team_CTF_redspawn': 'Team0', 'team_CTF_redplayer': 'Team0',
    'team_CTF_bluespawn': 'Team1', 'team_CTF_blueplayer': 'Team1',
}

tools = unreal.AssetToolsHelpers.get_asset_tools()
eal = unreal.EditorAssetLibrary
mel = unreal.MaterialEditingLibrary

manifest = json.load(open(os.path.join(STAGING, 'manifest_maps.json')))

# -ExecutePythonScript doesn't forward extra args cleanly across all UE
# versions; read a sibling _import_targets.json instead (written by the
# caller) if present, else import every map in the manifest.
targets_path = os.path.join(STAGING, '_import_targets.json')
if os.path.isfile(targets_path):
    MAP_NAMES = json.load(open(targets_path))
else:
    MAP_NAMES = list(manifest['maps'].keys())


def import_file(filename, dest_path, asset_name, pipeline_overrides=None):
    task = unreal.AssetImportTask()
    task.filename = filename
    task.destination_path = dest_path
    task.destination_name = asset_name
    task.automated = True
    task.save = True
    task.replace_existing = True
    if pipeline_overrides:
        pipeline_overrides(task)
    tools.import_asset_tasks([task])
    for p in task.imported_object_paths:
        a = unreal.load_asset(p)
        if a:
            want = f'{dest_path}/{asset_name}'
            if p.split('.')[0] != want:
                eal.rename_asset(p, want)
                a = unreal.load_asset(want)
            return a
    return None


def import_glb(filename, dest_path, asset_name):
    def override(task):
        pipeline = unreal.InterchangeGenericAssetsPipeline()
        pipeline.mesh_pipeline.import_static_meshes = True
        pipeline.mesh_pipeline.import_skeletal_meshes = False
        pipeline.material_pipeline.import_materials = False
        pipeline.material_pipeline.texture_pipeline.import_textures = False
        stack = unreal.InterchangePipelineStackOverride()
        stack.add_pipeline(pipeline)
        task.options = stack
    return import_file(filename, dest_path, asset_name, override)


# ---- shared Unlit masters (built once, reused by every map) ----
def build_master(name, blend_mode):
    path = f'{SHARED_ROOT}/Materials/{name}'
    if eal.does_asset_exist(path):
        return unreal.load_asset(path)
    mat = tools.create_asset(name, f'{SHARED_ROOT}/Materials', unreal.Material, unreal.MaterialFactoryNew())
    mat.set_editor_property('shading_model', unreal.MaterialShadingModel.MSM_UNLIT)
    mat.set_editor_property('blend_mode', blend_mode)
    mat.set_editor_property('two_sided', True)
    # Headless-created materials never go through the editor's interactive
    # auto-usage-flag-detect-and-resave prompt - without this, the material
    # compiles fine in the editor (missing permutations get compiled on
    # demand) but is invisible/broken in PIE and packaged builds. Same class
    # of bug found and fixed in ImportOAAssets.py's character materials.
    mat.set_editor_property('used_with_static_mesh', True)

    tex_param = mel.create_material_expression(mat, unreal.MaterialExpressionTextureSampleParameter2D, -600, -100)
    tex_param.set_editor_property('parameter_name', 'Diffuse')

    lm_coord = mel.create_material_expression(mat, unreal.MaterialExpressionTextureCoordinate, -900, 100)
    lm_coord.coordinate_index = 1
    lm_tex = mel.create_material_expression(mat, unreal.MaterialExpressionTextureSampleParameter2D, -600, 100)
    lm_tex.set_editor_property('parameter_name', 'Lightmap')
    mel.connect_material_expressions(lm_coord, '', lm_tex, 'UVs')

    vcolor = mel.create_material_expression(mat, unreal.MaterialExpressionVertexColor, -600, 250)

    overbright = mel.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, -600, 350)
    overbright.set_editor_property('parameter_name', 'Overbright')
    overbright.set_editor_property('default_value', 2.0)

    mul1 = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, -350, -50)
    mel.connect_material_expressions(tex_param, 'RGB', mul1, 'A')
    mel.connect_material_expressions(lm_tex, 'RGB', mul1, 'B')
    mul2 = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, -200, 0)
    mel.connect_material_expressions(mul1, '', mul2, 'A')
    mel.connect_material_expressions(vcolor, 'RGB', mul2, 'B')
    mul3 = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, -50, 0)
    mel.connect_material_expressions(mul2, '', mul3, 'A')
    mel.connect_material_expressions(overbright, '', mul3, 'B')

    mel.connect_material_property(mul3, '', unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    if blend_mode != unreal.BlendMode.BLEND_OPAQUE:
        opacity = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, -350, -200)
        mel.connect_material_expressions(tex_param, 'A', opacity, 'A')
        mel.connect_material_expressions(vcolor, 'A', opacity, 'B')
        mel.connect_material_property(opacity, '', unreal.MaterialProperty.MP_OPACITY)
    mel.recompile_material(mat)
    eal.save_loaded_asset(mat)
    return mat


MASTERS = None


def get_masters():
    global MASTERS
    if MASTERS is None:
        MASTERS = {
            'Opaque': build_master('M_OAW_Opaque', unreal.BlendMode.BLEND_OPAQUE),
            'Masked': build_master('M_OAW_Masked', unreal.BlendMode.BLEND_MASKED),
            'Translucent': build_master('M_OAW_Translucent', unreal.BlendMode.BLEND_TRANSLUCENT),
            'Additive': build_master('M_OAW_Additive', unreal.BlendMode.BLEND_ADDITIVE),
        }
    return MASTERS


_texture_cache = {}


def import_texture_cached(rel_path):
    """rel_path is Assets-relative (e.g. 'textures/e7/e7bricks01.jpg'), as
    produced by q3shader.resolve_diffuse. Shared across every map that uses
    the same OA texture theme, so a batch B3 run doesn't reimport per-map."""
    if rel_path in _texture_cache:
        return _texture_cache[rel_path]
    safe_name = 'T_' + rel_path.replace('/', '_').replace('.', '_')
    dest = f'{SHARED_ROOT}/Textures'
    path = f'{dest}/{safe_name}'
    if eal.does_asset_exist(path):
        tex = unreal.load_asset(path)
    else:
        tex = import_file(os.path.join(ASSETS, rel_path), dest, safe_name)
        if tex:
            eal.save_loaded_asset(tex)
    _texture_cache[rel_path] = tex
    return tex


_mic_cache = {}


def make_mic(map_dest, bucket, tex_rel_path, lightmap_tex):
    """One MaterialInstanceConstant per (map, bucket, texture) combo, kept
    under the map's own OAMaps folder - NOT shared across maps, because the
    lightmap atlas parameter is per-map even when two maps reuse the same OA
    texture theme (e.g. e7/e7bricks01 shows up in several classics). Only the
    raw diffuse Texture2D import is shared globally via import_texture_cached."""
    key = (map_dest, bucket, tex_rel_path)
    if key in _mic_cache:
        return _mic_cache[key]
    masters = get_masters()
    parent = masters.get(bucket, masters['Opaque'])
    diffuse_tex = import_texture_cached(tex_rel_path) if tex_rel_path else None
    safe_name = (tex_rel_path or 'notex').replace('/', '_').replace('.', '_')
    name = f'MI_{bucket}_{safe_name}'
    dest = f'{map_dest}/Materials'
    path = f'{dest}/{name}'
    if eal.does_asset_exist(path):
        mic = unreal.load_asset(path)
    else:
        mic = tools.create_asset(name, dest, unreal.MaterialInstanceConstant,
                                 unreal.MaterialInstanceConstantFactoryNew())
        mic.set_editor_property('parent', parent)
        if diffuse_tex:
            mel.set_material_instance_texture_parameter_value(mic, 'Diffuse', diffuse_tex)
        if lightmap_tex:
            mel.set_material_instance_texture_parameter_value(mic, 'Lightmap', lightmap_tex)
        eal.save_loaded_asset(mic)
    _mic_cache[key] = mic
    return mic


def spawn(world_actor_subsystem, cls, location, rotation=None, label=None):
    actor = world_actor_subsystem.spawn_actor_from_class(cls, location, rotation or unreal.Rotator())
    if label:
        actor.set_actor_label(label)
    return actor


def import_map(map_name):
    entry = manifest['maps'].get(map_name)
    if not entry:
        unreal.log_error(f'[OAMap] {map_name}: not in manifest_maps.json (run stage_oa_maps.py first)')
        return

    map_dest = f'/Game/Arena/OAMaps/{map_name.capitalize()}'
    if eal.does_directory_exist(map_dest):
        eal.delete_directory(map_dest)

    level_path = f'{LEVEL_ROOT}/{map_name}'
    les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    if eal.does_asset_exist(level_path):
        les.load_level(level_path)
        for actor in list(eas.get_all_level_actors()):
            eas.destroy_actor(actor)
    elif not les.new_level(level_path):
        unreal.log_error(f'[OAMap] {map_name}: failed to create level {level_path}')
        return

    # ---- lightmap ----
    lightmap_tex = None
    if entry.get('lightmap_tga'):
        lightmap_tex = import_file(entry['lightmap_tga'], map_dest, f'T_{map_name}_Lightmap')
        if lightmap_tex:
            lightmap_tex.set_editor_property('srgb', True)
            lightmap_tex.set_editor_property('mip_gen_settings', unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS)
            lightmap_tex.set_editor_property('lod_group', unreal.TextureGroup.TEXTUREGROUP_UI)
            lightmap_tex.modify()
            eal.save_loaded_asset(lightmap_tex)

    # ---- world mesh ----
    world_mesh = None
    if entry.get('world_glb'):
        world_mesh = import_glb(entry['world_glb'], map_dest, f'SM_{map_name}_World')
    if world_mesh:
        body_setup = world_mesh.get_editor_property('body_setup')
        if body_setup:
            body_setup.set_editor_property('collision_trace_flag', unreal.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE)

        # glTF primitives with no 'material' index import as one slot per
        # primitive IN ORDER with auto-generated names - nothing meaningful to
        # string-match on - so zip by index against the manifest's own
        # per-primitive (bucket, texture) list instead (same iteration order
        # stage_oa_maps.py used to build the GLB's primitives array).
        prim_info = entry.get('primitives', [])
        static_materials = world_mesh.get_editor_property('static_materials')
        if len(prim_info) != len(static_materials):
            unreal.log_warning(f'[OAMap] {map_name}: primitive count mismatch '
                               f'(manifest={len(prim_info)} mesh={len(static_materials)}) - '
                               f'material assignment may be wrong')
        for i in range(len(static_materials)):
            info = prim_info[i] if i < len(prim_info) else {'bucket': 'Opaque', 'texture': None}
            mic = make_mic(map_dest, info['bucket'], info['texture'], lightmap_tex)
            world_mesh.set_material(i, mic)
        eal.save_loaded_asset(world_mesh)

    # ---- collision mesh ----
    collision_mesh = None
    if entry.get('collision_glb'):
        collision_mesh = import_glb(entry['collision_glb'], map_dest, f'SM_{map_name}_Collision')
    if collision_mesh:
        body_setup = collision_mesh.get_editor_property('body_setup')
        if body_setup:
            body_setup.set_editor_property('collision_trace_flag', unreal.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE)
        eal.save_loaded_asset(collision_mesh)

    # ---- spawn world mesh + collision actors ----
    if world_mesh:
        world_actor = spawn(eas, unreal.StaticMeshActor, unreal.Vector(0, 0, 0), label=f'{map_name}_World')
        world_actor.get_editor_property('static_mesh_component').set_static_mesh(world_mesh)
        world_actor.get_editor_property('static_mesh_component').set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION)
    if collision_mesh:
        coll_actor = spawn(eas, unreal.StaticMeshActor, unreal.Vector(0, 0, 0), label=f'{map_name}_Collision')
        coll_comp = coll_actor.get_editor_property('static_mesh_component')
        coll_comp.set_static_mesh(collision_mesh)
        coll_comp.set_visibility(False)
        coll_comp.set_collision_enabled(unreal.CollisionEnabled.QUERY_AND_PHYSICS)
        coll_comp.set_collision_response_to_all_channels(unreal.CollisionResponseType.ECR_BLOCK)

    # ---- entities: player starts (generic + team-tagged CTF spawns) ----
    spawned_starts = 0
    for e in entry['entities']:
        cn = e.get('classname')
        team_tag = TEAM_SPAWN_TAG.get(cn)
        if (cn not in ('info_player_deathmatch', 'info_player_start') and not team_tag) or 'location_ue' not in e:
            continue
        x, y, z = e['location_ue']
        yaw = e.get('yaw_ue', 0.0)
        start = spawn(eas, unreal.PlayerStart, unreal.Vector(x, y, z + 50.0), unreal.Rotator(pitch=0, yaw=yaw, roll=0),
                      label=f'Start_{spawned_starts}')
        if team_tag:
            start.set_editor_property('tags', [team_tag])
        spawned_starts += 1

    # ---- entities: item/weapon/ammo/powerup pickups ----
    spawned_items = 0
    skipped_unsupported = {}
    for e in entry['entities']:
        cn = e.get('classname')
        if cn is None or 'location_ue' not in e:
            continue
        item_class_name = ITEM_CLASS_BY_ENTITY.get(cn)
        if item_class_name:
            item_class = getattr(unreal, item_class_name)
            x, y, z = e['location_ue']
            pickup = spawn(eas, unreal.ArenaPickupSpawner, unreal.Vector(x, y, z + 20.0),
                           label=f'Pickup_{spawned_items}_{cn}')
            pickup.set_editor_property('item_definition', item_class)
            spawned_items += 1
        elif cn in UNSUPPORTED_ENTITY_CLASSES:
            skipped_unsupported[cn] = skipped_unsupported.get(cn, 0) + 1
    for cn, count in skipped_unsupported.items():
        unreal.log_warning(f'[OAMap] {map_name}: skipped {count}x "{cn}" '
                           f'(unimplemented game feature, not spawned)')

    # ---- entities: CTF flags ----
    spawned_flags = 0
    for e in entry['entities']:
        cn = e.get('classname')
        team_id = {'team_CTF_redflag': 0, 'team_CTF_blueflag': 1}.get(cn)
        if team_id is None or 'location_ue' not in e:
            continue
        x, y, z = e['location_ue']
        flag = spawn(eas, unreal.ArenaFlag, unreal.Vector(x, y, z + 20.0),
                     label=f'Flag_{"Red" if team_id == 0 else "Blue"}')
        flag.set_editor_property('team_id', team_id)
        spawned_flags += 1

    # ---- entities: teleporters (destinations first, then triggers linked by
    # target/targetname - trigger_teleport is a brush entity, sized+placed
    # from its BSP submodel bounds via stage_oa_maps.py's brush_extent_ue).
    # Q3's target/targetname link is a pure string key with NO classname
    # requirement - several stock/community maps point trigger_teleport at a
    # generic info_notnull/target_position rather than misc_teleporter_dest,
    # so match by "is this targetname actually referenced by a
    # trigger_teleport" rather than requiring a specific classname (still
    # only spawns a destination for entities actually used this way, not
    # every stray info_notnull in the map). ----
    teleport_targets = {e['target'] for e in entry['entities']
                        if e.get('classname') == 'trigger_teleport' and e.get('target')}
    dest_by_targetname = {}
    for e in entry['entities']:
        targetname = e.get('targetname')
        if not targetname or targetname not in teleport_targets or 'location_ue' not in e:
            continue
        x, y, z = e['location_ue']
        yaw = e.get('yaw_ue', 0.0)
        dest = spawn(eas, unreal.ArenaTeleportDestination, unreal.Vector(x, y, z), unreal.Rotator(pitch=0, yaw=yaw, roll=0),
                     label=f'TeleportDest_{targetname}')
        dest_by_targetname[targetname] = dest

    spawned_teleporters = 0
    for e in entry['entities']:
        if e.get('classname') != 'trigger_teleport' or 'location_ue' not in e:
            continue
        target = e.get('target')
        dest = dest_by_targetname.get(target)
        if not dest:
            unreal.log_warning(f'[OAMap] {map_name}: trigger_teleport target "{target}" '
                               f'has no matching destination entity - skipped')
            continue
        x, y, z = e['location_ue']
        teleporter = spawn(eas, unreal.ArenaTeleporter, unreal.Vector(x, y, z),
                           label=f'Teleporter_{spawned_teleporters}')
        teleporter.set_editor_property('destination', dest)
        ext = e.get('brush_extent_ue')
        if ext:
            teleporter.get_editor_property('trigger_volume').set_editor_property(
                'box_extent', unreal.Vector(*ext))
        spawned_teleporters += 1

    # ---- entities: jump pads (trigger_push, aimed at a target/target_position
    # or info_notnull "apex" entity via target/targetname - same classname-
    # agnostic link as teleporters above). Previously silently dropped
    # entirely (absent from ITEM_CLASS_BY_ENTITY, the dedicated per-classname
    # loops, AND UNSUPPORTED_ENTITY_CLASSES - not even logged as skipped),
    # stranding bots and players on any map whose connectivity relies on a
    # jump pad. AArenaJumpPad's ApexTarget just needs an actor to read
    # GetActorLocation() from, so a plain TargetPoint stands in for the
    # (unspawned) Q3 aim entity, same role ArenaTeleportDestination plays for
    # trigger_teleport's target. ----
    push_targets = {e['target'] for e in entry['entities']
                    if e.get('classname') == 'trigger_push' and e.get('target')}
    apex_by_targetname = {}
    for e in entry['entities']:
        targetname = e.get('targetname')
        if not targetname or targetname not in push_targets or 'location_ue' not in e:
            continue
        x, y, z = e['location_ue']
        apex_by_targetname[targetname] = spawn(eas, unreal.TargetPoint, unreal.Vector(x, y, z),
                                               label=f'JumpPadApex_{targetname}')

    spawned_jump_pads = 0
    for e in entry['entities']:
        if e.get('classname') != 'trigger_push' or 'location_ue' not in e:
            continue
        target = e.get('target')
        apex = apex_by_targetname.get(target)
        if not apex:
            unreal.log_warning(f'[OAMap] {map_name}: trigger_push target "{target}" '
                               f'has no matching apex entity - skipped')
            continue
        x, y, z = e['location_ue']
        pad = spawn(eas, unreal.ArenaJumpPad, unreal.Vector(x, y, z),
                    label=f'JumpPad_{spawned_jump_pads}')
        pad.set_editor_property('apex_target', apex)
        ext = e.get('brush_extent_ue')
        if ext:
            pad.get_editor_property('trigger_volume').set_editor_property(
                'box_extent', unreal.Vector(*ext))
        spawned_jump_pads += 1

    # ---- map-bounds safety net (user feedback: Q3 has no engine kill-Z
    # fallback we can rely on - a gap in collision extraction must not let
    # characters fall forever) ----
    bmin, bmax = entry['bounds_ue_min'], entry['bounds_ue_max']
    pad = [max(abs(bmax[i] - bmin[i]) * 0.2, 500.0) for i in range(3)]
    center = tuple((bmin[i] + bmax[i]) / 2.0 for i in range(3))
    extent = tuple(abs(bmax[i] - bmin[i]) / 2.0 + pad[i] for i in range(3))
    kill_z = bmin[2] - pad[2] - 1000.0
    kill_volume = spawn(eas, unreal.ArenaHurtVolume, unreal.Vector(center[0], center[1], kill_z),
                         label=f'{map_name}_KillVolume_TheVoid')
    kill_volume.set_editor_property('instant_kill', True)
    kill_volume.get_editor_property('trigger_volume').set_editor_property(
        'box_extent', unreal.Vector(extent[0], extent[1], 200.0))

    # ---- lighting + nav ----
    sky = spawn(eas, unreal.SkyLight, center, label=f'{map_name}_SkyLight')
    sky_comp = sky.get_editor_property('light_component')
    sky_comp.set_editor_property('mobility', unreal.ComponentMobility.MOVABLE)
    sky_comp.set_editor_property('real_time_capture', True)
    sun = spawn(eas, unreal.DirectionalLight, unreal.Vector(center[0], center[1], bmax[2] + 500.0),
                unreal.Rotator(pitch=-55, yaw=30, roll=0), label=f'{map_name}_Sun')
    sun.get_editor_property('directional_light_component').set_editor_property('intensity', 5.0)
    sun.get_editor_property('directional_light_component').set_editor_property(
        'mobility', unreal.ComponentMobility.MOVABLE)
    spawn(eas, unreal.SkyAtmosphere, unreal.Vector(0, 0, 0), label=f'{map_name}_SkyAtmosphere')

    nav = spawn(eas, unreal.NavMeshBoundsVolume, center, label=f'{map_name}_NavBounds')
    nav.set_actor_scale3d(unreal.Vector(extent[0] / 100.0, extent[1] / 100.0, extent[2] / 100.0))

    if not unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True, True):
        unreal.log_warning(f'[OAMap] {map_name}: save_dirty_packages reported a failure')

    expected_starts = sum(1 for e in entry['entities']
                         if e.get('classname') in ('info_player_deathmatch', 'info_player_start')
                         or e.get('classname') in TEAM_SPAWN_TAG)
    unreal.log(f'[OAMap] {map_name}: world={bool(world_mesh)} collision={bool(collision_mesh)} '
               f'player_starts={spawned_starts}/{expected_starts} '
               f'items={spawned_items} flags={spawned_flags} teleporters={spawned_teleporters} '
               f'jump_pads={spawned_jump_pads} level={level_path}')


failed_maps = []
for name in MAP_NAMES:
    try:
        import_map(name)
    except Exception as ex:
        # ~70 varied third-party maps WILL include outliers - one map's bug
        # must not abort the whole batch. Logged, not silently skipped.
        unreal.log_error(f'[OAMap] {name}: FAILED - {ex}')
        failed_maps.append(name)

if failed_maps:
    unreal.log_error(f'[OAMap] {len(failed_maps)}/{len(MAP_NAMES)} map(s) FAILED: {", ".join(failed_maps)}')
unreal.log(f'[OAMap] import complete ({len(MAP_NAMES) - len(failed_maps)}/{len(MAP_NAMES)} succeeded)')
